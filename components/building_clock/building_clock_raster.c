#include "building_clock_render.h"

#include <stdlib.h>
#include <string.h>

static bool command_tiles(const building_clock_draw_command_t* command, building_clock_draw_rect_t* tiles) {
    int x1 = command->x, y1 = command->y;
    int x2 = command->line ? command->w : x1 + command->w - 1;
    int y2 = command->line ? command->h : y1 + command->h - 1;
    if (x2 < x1) {
        int swap = x1;
        x1 = x2;
        x2 = swap;
    }
    if (y2 < y1) {
        int swap = y1;
        y1 = y2;
        y2 = swap;
    }
    if (x1 > 479 || y1 > 479 || x2 < 0 || y2 < 0)
        return false;
    if (x1 < 0)
        x1 = 0;
    if (y1 < 0)
        y1 = 0;
    if (x2 > 479)
        x2 = 479;
    if (y2 > 479)
        y2 = 479;
    *tiles = (building_clock_draw_rect_t){x1 / 32, y1 / 32, x2 / 32 - x1 / 32 + 1, y2 / 32 - y1 / 32 + 1};
    return true;
}

static void mark_command(building_clock_render_cache_t* cache, const building_clock_draw_command_t* command) {
    building_clock_draw_rect_t tiles;
    if (!command_tiles(command, &tiles))
        return;
    for (int y = tiles.y; y < tiles.y + tiles.h; y++)
        memset(&cache->dirty[y * 15 + tiles.x], 1, (size_t)tiles.w);
}

static bool command_is_dirty(const building_clock_render_cache_t* cache, const building_clock_draw_command_t* command) {
    building_clock_draw_rect_t tiles;
    if (!command_tiles(command, &tiles))
        return false;
    for (int y = tiles.y; y < tiles.y + tiles.h; y++)
        for (int x = tiles.x; x < tiles.x + tiles.w; x++)
            if (cache->dirty[y * 15 + x])
                return true;
    return false;
}

static void record_command(building_clock_surface_t* s, int x, int y, int w, int h, bool line) {
    building_clock_render_cache_t* cache = s->cache;
    if (cache->recording_count >= BUILDING_CLOCK_RENDER_MAX_COMMANDS) {
        cache->overflow = true;
        return;
    }
    const building_clock_draw_command_t command = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, s->color, line};
    const uint32_t index = cache->recording_count++;
    if (index >= cache->count || memcmp(&command, &cache->commands[index], sizeof(command)) != 0) {
        if (index < cache->count)
            mark_command(cache, &cache->commands[index]);
        mark_command(cache, &command);
        cache->commands[index] = command;
    }
}

static void fill_span(uint16_t* pixels, int count, uint16_t color) {
    for (int x = 0; x < count; x++)
        pixels[x] = color;
}

bool building_clock_surface_init(building_clock_surface_t* s, uint16_t* pixels, int width, int height, size_t stride) {
    if (s == NULL || pixels == NULL || width <= 0 || height <= 0 || width > 4096 || height > 4096 || stride < (size_t)width)
        return false;
    *s = (building_clock_surface_t){.pixels = pixels, .stride = stride, .width = width, .height = height, .clip = {0, 0, width, height}, .scale = 1U};
    return true;
}

int building_clock_draw_color(building_clock_surface_t* s, unsigned r, unsigned g, unsigned b, unsigned a) {
    (void)a; /* Accepted artwork is opaque. No blending or dithering. */
    s->color = (uint16_t)(((r >> 3U) << 11U) | ((g >> 2U) << 5U) | (b >> 3U));
    return 0;
}

int building_clock_draw_fill(building_clock_surface_t* s, const building_clock_draw_rect_t* rect) {
    if (rect->w <= 0 || rect->h <= 0)
        return 0;
    if (s->cache != NULL && s->cache->recording) {
        record_command(s, rect->x, rect->y, rect->w, rect->h, false);
        return 0;
    }
    int x1 = rect->x * (int)s->scale, y1 = rect->y * (int)s->scale;
    int x2 = x1 + rect->w * (int)s->scale, y2 = y1 + rect->h * (int)s->scale;
    if (x1 < s->clip.x)
        x1 = s->clip.x;
    if (y1 < s->clip.y)
        y1 = s->clip.y;
    if (x2 > s->clip.x + s->clip.w)
        x2 = s->clip.x + s->clip.w;
    if (y2 > s->clip.y + s->clip.h)
        y2 = s->clip.y + s->clip.h;
    if (x1 < 0)
        x1 = 0;
    if (y1 < 0)
        y1 = 0;
    if (x2 > s->width)
        x2 = s->width;
    if (y2 > s->height)
        y2 = s->height;
    if (x1 >= x2 || y1 >= y2)
        return 0;
    for (int y = y1; y < y2; y++) {
        uint16_t* row = s->pixels + (size_t)y * s->stride;
        if (s->cache == NULL) {
            fill_span(row + x1, x2 - x1, s->color);
        } else {
            int x = x1;
            while (x < x2) {
                const int end = ((x / 32 + 1) * 32 < x2) ? (x / 32 + 1) * 32 : x2;
                if (s->cache->dirty[(unsigned)y / 32U * 15U + (unsigned)x / 32U])
                    fill_span(row + x, end - x, s->color);
                x = end;
            }
        }
    }
    return 0;
}

int building_clock_draw_fills(building_clock_surface_t* s, const building_clock_draw_rect_t* rects, int count) {
    for (int i = 0; i < count; i++)
        building_clock_draw_fill(s, &rects[i]);
    return 0;
}

int building_clock_draw_line(building_clock_surface_t* s, int x1, int y1, int x2, int y2) {
    if (s->cache != NULL && s->cache->recording) {
        record_command(s, x1, y1, x2, y2, true);
        return 0;
    }
    /* Most site geometry is axis-aligned. A span has the same inclusive pixels
     * as Bresenham, without clipping and dispatching each pixel separately. */
    if (x1 == x2 || y1 == y2) {
        const building_clock_draw_rect_t span = {x1 < x2 ? x1 : x2, y1 < y2 ? y1 : y2, x1 == x2 ? 1 : abs(x2 - x1) + 1, y1 == y2 ? 1 : abs(y2 - y1) + 1};
        return building_clock_draw_fill(s, &span);
    }
    int dx = x2 >= x1 ? x2 - x1 : x1 - x2;
    int dy = y2 >= y1 ? y2 - y1 : y1 - y2;
    const int sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1;
    int error = dx - dy;
    for (;;) {
        const building_clock_draw_rect_t pixel = {x1, y1, 1, 1};
        building_clock_draw_fill(s, &pixel);
        if (x1 == x2 && y1 == y2)
            break;
        const int twice = 2 * error;
        if (twice >= -dy) {
            error -= dy;
            x1 += sx;
        }
        if (twice <= dx) {
            error += dx;
            y1 += sy;
        }
    }
    return 0;
}

int building_clock_draw_outline(building_clock_surface_t* s, const building_clock_draw_rect_t* r) {
    if (r->w <= 0 || r->h <= 0)
        return 0;
    building_clock_draw_line(s, r->x, r->y, r->x + r->w - 1, r->y);
    building_clock_draw_line(s, r->x, r->y + r->h - 1, r->x + r->w - 1, r->y + r->h - 1);
    building_clock_draw_line(s, r->x, r->y, r->x, r->y + r->h - 1);
    building_clock_draw_line(s, r->x + r->w - 1, r->y, r->x + r->w - 1, r->y + r->h - 1);
    return 0;
}

int building_clock_draw_clear(building_clock_surface_t* s) {
    if (s->cache != NULL && s->cache->recording) {
        if (s->cache->background != s->color)
            memset(s->cache->dirty, 1, sizeof(s->cache->dirty));
        s->cache->background = s->color;
        return 0;
    }
    for (int y = 0; y < s->height; y++) {
        uint16_t* row = s->pixels + (size_t)y * s->stride;
        for (int x = 0; x < s->width; x++)
            row[x] = s->color;
    }
    return 0;
}

building_clock_render_stats_t building_clock_render_incremental(building_clock_surface_t* s, const uint16_t* front, const building_clock_scene_snapshot_t* scene,
                                                                building_clock_render_cache_t* cache) {
    building_clock_render_stats_t stats = {0};
    if (s == NULL || front == NULL || scene == NULL || cache == NULL)
        return stats;
    if (s->width != 480 || s->height != 480 || s->scale != 1U || s->clip.x != 0 || s->clip.y != 0 || s->clip.w != 480 || s->clip.h != 480) {
        cache->valid = false;
        building_clock_render(s, scene, NULL);
        stats.full_redraw = true;
        stats.changed_tiles = BUILDING_CLOCK_RENDER_TILE_COUNT;
        return stats;
    }
    memset(cache->dirty, cache->valid ? 0 : 1, sizeof(cache->dirty));
    cache->recording_count = 0;
    cache->overflow = false;
    cache->recording = true;
    s->cache = cache;
    building_clock_render(s, scene, NULL);
    cache->recording = false;
    for (uint32_t index = cache->recording_count; index < cache->count; index++)
        mark_command(cache, &cache->commands[index]);
    cache->count = cache->recording_count;
    stats.commands = cache->count;
    if (cache->overflow) {
        s->cache = NULL;
        building_clock_render(s, scene, NULL);
        memset(cache->synchronize, 1, sizeof(cache->synchronize));
        cache->valid = false;
        stats.full_redraw = true;
        stats.dirty_tiles = BUILDING_CLOCK_RENDER_TILE_COUNT;
        stats.changed_tiles = BUILDING_CLOCK_RENDER_TILE_COUNT;
        return stats;
    }
    for (unsigned tile = 0; tile < BUILDING_CLOCK_RENDER_TILE_COUNT; tile++) {
        const unsigned x = tile % 15U * 32U, y = tile / 15U * 32U;
        if (cache->dirty[tile]) {
            stats.dirty_tiles++;
            for (unsigned row = y; row < y + 32U; row++)
                fill_span(s->pixels + row * s->stride + x, 32, cache->background);
        } else if (cache->synchronize[tile]) {
            stats.copied_tiles++;
            for (unsigned row = y; row < y + 32U; row++)
                memcpy(s->pixels + row * s->stride + x, front + row * s->stride + x, 32U * sizeof(uint16_t));
        }
    }
    for (uint32_t i = 0; stats.dirty_tiles != 0U && i < cache->count; i++) {
        const building_clock_draw_command_t* command = &cache->commands[i];
        if (!command_is_dirty(cache, command))
            continue;
        s->color = command->color;
        if (command->line)
            building_clock_draw_line(s, command->x, command->y, command->w, command->h);
        else {
            const building_clock_draw_rect_t rect = {command->x, command->y, command->w, command->h};
            building_clock_draw_fill(s, &rect);
        }
    }
    for (unsigned tile = 0; tile < BUILDING_CLOCK_RENDER_TILE_COUNT; tile++) {
        if (!cache->dirty[tile])
            continue;
        const unsigned x = tile % 15U * 32U, y = tile / 15U * 32U;
        for (unsigned row = y; row < y + 32U; row++) {
            if (memcmp(s->pixels + row * s->stride + x, front + row * s->stride + x, 32U * sizeof(uint16_t)) != 0) {
                stats.changed_tiles++;
                break;
            }
        }
    }
    memcpy(cache->synchronize, cache->dirty, sizeof(cache->dirty));
    cache->valid = true;
    s->cache = NULL;
    return stats;
}
