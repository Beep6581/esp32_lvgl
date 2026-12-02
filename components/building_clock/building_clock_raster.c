#include "building_clock_render.h"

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
    for (int y = y1; y < y2; y++) {
        uint16_t* row = s->pixels + (size_t)y * s->stride;
        for (int x = x1; x < x2; x++)
            row[x] = s->color;
    }
    return 0;
}

int building_clock_draw_fills(building_clock_surface_t* s, const building_clock_draw_rect_t* rects, int count) {
    for (int i = 0; i < count; i++)
        building_clock_draw_fill(s, &rects[i]);
    return 0;
}

int building_clock_draw_line(building_clock_surface_t* s, int x1, int y1, int x2, int y2) {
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
    for (int y = 0; y < s->height; y++) {
        uint16_t* row = s->pixels + (size_t)y * s->stride;
        for (int x = 0; x < s->width; x++)
            row[x] = s->color;
    }
    return 0;
}
