/* Shared artwork, extracted without changing pose calculations or draw order.
 * Private to the renderer and desktop art fixtures. Static inline helpers let
 * fixtures exercise individual poses without expanding the public API. */
#include "building_clock_accidents.h"
#include "building_clock_animals.h"
#include "building_clock_geometry.h"
#include "building_clock_render.h"
#include "glcdfont_5x7.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

static inline const char* lifecycle_name(building_clock_digit_lifecycle_t lifecycle) {
    switch (lifecycle) {
    case BUILDING_CLOCK_DIGIT_STABLE:
        return "STABLE";
    case BUILDING_CLOCK_DIGIT_PREPARING:
        return "PREP";
    case BUILDING_CLOCK_DIGIT_EVACUATING:
        return "EVAC";
    case BUILDING_CLOCK_DIGIT_COLLAPSING:
        return "FALL";
    case BUILDING_CLOCK_DIGIT_SETTLING:
        return "SETTLE";
    case BUILDING_CLOCK_DIGIT_CLEARING:
        return "CLEAR";
    case BUILDING_CLOCK_DIGIT_FOUNDATION:
        return "FOUND";
    case BUILDING_CLOCK_DIGIT_STRUCTURE:
        return "BUILD";
    case BUILDING_CLOCK_DIGIT_RECOGNIZABLE:
        return "SHAPE";
    case BUILDING_CLOCK_DIGIT_FINISHING:
        return "FINISH";
    case BUILDING_CLOCK_DIGIT_COMPLETE:
        return "DONE";
    default:
        return "?";
    }
}

static const building_clock_draw_color_t COLOR_BACKGROUND = {7, 8, 13, 255};
static const building_clock_draw_color_t COLOR_STEEL = {105, 122, 193, 255};
static const building_clock_draw_color_t COLOR_STEEL_DARK = {48, 57, 99, 255};
static const building_clock_draw_color_t COLOR_LADDER = {238, 206, 105, 255};
static const building_clock_draw_color_t COLOR_CRANE = {47, 148, 211, 255};
static const building_clock_draw_color_t COLOR_CRANE_DARK = {26, 63, 102, 255};
static const building_clock_draw_color_t COLOR_MASONRY = {205, 92, 54, 255};
static const building_clock_draw_color_t COLOR_MASONRY_LIGHT = {239, 126, 67, 255};
static const building_clock_draw_color_t COLOR_MASONRY_DARK = {104, 42, 34, 255};
static const building_clock_draw_color_t COLOR_WORKER = {239, 228, 195, 255};
static const building_clock_draw_color_t COLOR_WORKER_ACTION = {255, 242, 129, 255};
static const building_clock_draw_color_t COLOR_HAZARD = {221, 54, 62, 255};
static const building_clock_draw_color_t COLOR_DEBUG = {76, 215, 199, 255};
static const building_clock_draw_color_t COLOR_TEXT = {213, 220, 232, 255};
static const building_clock_draw_color_t COLOR_ROPE = {157, 104, 57, 255};
static const building_clock_draw_color_t COLOR_SKIN = {226, 169, 116, 255};
static const building_clock_draw_color_t COLOR_BOOTS = {87, 57, 48, 255};
static const building_clock_draw_color_t COLOR_MOUSE_FUR = {104, 112, 137, 255};
static const building_clock_draw_color_t COLOR_MOUSE_PAWS = {247, 185, 157, 255};
static const building_clock_draw_color_t COLOR_MOUSE_WHISKERS = {242, 229, 198, 255};
static const building_clock_draw_color_t COLOR_BOTTLE = {42, 146, 76, 255};
static const building_clock_draw_color_t COLOR_BOTTLE_LABEL = {68, 126, 228, 255};
static const building_clock_draw_color_t COLOR_DRINK = {236, 55, 65, 255};

static inline void set_color(building_clock_surface_t* renderer, building_clock_draw_color_t color) {
    (void)building_clock_draw_color(renderer, color.r, color.g, color.b, color.a);
}

static inline void draw_limb(building_clock_surface_t* renderer, int x1, int y1, int x2, int y2, building_clock_draw_color_t color) {
    set_color(renderer, color);
    (void)building_clock_draw_line(renderer, x1, y1, x2, y2);
    (void)building_clock_draw_line(renderer, x1 + 1, y1, x2 + 1, y2);
}

static inline void fill_rect(building_clock_surface_t* renderer, int x, int y, int width, int height, building_clock_draw_color_t color) {
    const building_clock_draw_rect_t rect = {.x = x, .y = y, .w = width, .h = height};
    set_color(renderer, color);
    (void)building_clock_draw_fill(renderer, &rect);
}

static inline void outline_rect(building_clock_surface_t* renderer, building_clock_rect_t area, building_clock_draw_color_t color) {
    const building_clock_draw_rect_t rect = {.x = area.x, .y = area.y, .w = area.width, .h = area.height};
    set_color(renderer, color);
    (void)building_clock_draw_outline(renderer, &rect);
}

static inline void draw_text(building_clock_surface_t* renderer, int x, int y, int scale, building_clock_draw_color_t color, const char* text) {
    set_color(renderer, color);
    for (const unsigned char* character = (const unsigned char*)text; *character != 0U; character++) {
        const uint8_t* columns = &glcdfont_5x7[(size_t)(*character) * GLCDFONT_5X7_GLYPH_BYTES];
        for (int column = 0; column < 5; column++) {
            for (int row = 0; row < 7; row++) {
                if ((columns[column] & (uint8_t)(1U << row)) != 0U) {
                    const building_clock_draw_rect_t pixel = {.x = x + column * scale, .y = y + row * scale, .w = scale, .h = scale};
                    (void)building_clock_draw_fill(renderer, &pixel);
                }
            }
        }
        x += 6 * scale;
    }
}

static inline void draw_platforms(building_clock_surface_t* renderer, const building_clock_world_t* world) {
    for (uint8_t index = 0U; index < world->platform_count; index++) {
        const building_clock_platform_t* platform = &world->platforms[index];
        const building_clock_draw_rect_t beam = {.x = platform->x_start, .y = platform->surface_y, .w = platform->x_end - platform->x_start + 1, .h = 10};
        set_color(renderer, COLOR_STEEL_DARK);
        (void)building_clock_draw_fill(renderer, &beam);
        fill_rect(renderer, beam.x, beam.y, beam.w, 3, COLOR_STEEL);
        fill_rect(renderer, beam.x, beam.y + beam.h - 2, beam.w, 2, COLOR_STEEL);
        for (int x = beam.x + 5; x + 7 < beam.x + beam.w; x += 13) {
            fill_rect(renderer, x, beam.y + 4, 7, 3, COLOR_BACKGROUND);
        }
    }
}

static inline void draw_ladders(building_clock_surface_t* renderer, const building_clock_world_t* world) {
    for (uint8_t index = 0U; index < world->ladder_count; index++) {
        const building_clock_ladder_t* ladder = &world->ladders[index];
        fill_rect(renderer, ladder->x - 4, ladder->top_y, 2, ladder->bottom_y - ladder->top_y + 1, COLOR_LADDER);
        fill_rect(renderer, ladder->x + 3, ladder->top_y, 2, ladder->bottom_y - ladder->top_y + 1, COLOR_LADDER);
        for (int y = ladder->top_y + 3; y < ladder->bottom_y; y += 7) {
            fill_rect(renderer, ladder->x - 3, y, 7, 2, COLOR_LADDER);
        }
    }
}

static inline void draw_locations(building_clock_surface_t* renderer, const building_clock_world_t* world, bool overlay) {
    for (uint8_t index = 0U; index < world->debris_bay_count; index++) {
        const building_clock_rect_t area = world->debris_bays[index].area;
        fill_rect(renderer, area.x, area.y + (int)area.height - 3, area.width, 3, COLOR_BOOTS);
        fill_rect(renderer, area.x, area.y + 3, 2, (int)area.height - 3, COLOR_BOOTS);
        fill_rect(renderer, area.x + (int)area.width - 2, area.y + 3, 2, (int)area.height - 3, COLOR_BOOTS);
        if (overlay) {
            outline_rect(renderer, area, COLOR_HAZARD);
        }
    }
    if (overlay) {
        for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
            outline_rect(renderer, world->digit_work_areas[digit].collapse_catch_area, COLOR_MASONRY_DARK);
        }
    }
    for (uint8_t index = 0U; index < world->staging_area_count; index++) {
        const building_clock_rect_t area = world->staging_areas[index].area;
        fill_rect(renderer, area.x, area.y + (int)area.height - 2, area.width, 2, COLOR_BOOTS);
        for (int x = area.x + 2; x < area.x + area.width - 2; x += 7) {
            fill_rect(renderer, x, area.y + (int)area.height - 4, 4, 2, COLOR_ROPE);
        }
        if (overlay) {
            outline_rect(renderer, area, COLOR_DEBUG);
        }
    }
    for (uint8_t index = 0U; index < world->depot_count; index++) {
        const building_clock_rect_t area = world->depots[index].area;
        fill_rect(renderer, area.x, area.y, area.width, area.height, COLOR_STEEL_DARK);
        fill_rect(renderer, area.x, area.y, area.width, 3, COLOR_STEEL);
        for (int y = area.y + 8; y < area.y + area.height - 4; y += 9) {
            fill_rect(renderer, area.x + 3, y, (int)area.width - 6, 3, COLOR_BOOTS);
            fill_rect(renderer, area.x + 4, y - 5, 6, 4, COLOR_MASONRY);
        }
        fill_rect(renderer, area.x, area.y, 2, area.height, COLOR_STEEL);
        fill_rect(renderer, area.x + (int)area.width - 2, area.y, 2, area.height, COLOR_STEEL);
    }
}

static inline void draw_recovery_sack(building_clock_surface_t* renderer, int x, int y) {
    fill_rect(renderer, x - 4, y - 5, 9, 6, COLOR_ROPE);
    fill_rect(renderer, x - 3, y - 7, 7, 3, COLOR_MASONRY_DARK);
    fill_rect(renderer, x - 2, y - 8, 2, 2, COLOR_MASONRY_LIGHT);
    fill_rect(renderer, x + 1, y - 7, 3, 2, COLOR_MASONRY);
    fill_rect(renderer, x - 3, y - 3, 1, 4, COLOR_LADDER);
}

static inline void draw_load_bundle(building_clock_surface_t* renderer, building_clock_point_t position, uint8_t count, building_clock_draw_color_t color);
#include "building_clock_work_art.inc"

static inline void draw_machinery(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    const building_clock_world_t* world = scene->world;
    for (uint8_t crane = 0U; crane < world->crane_count; crane++) {
        const building_clock_crane_layout_t* layout = &world->cranes[crane];
        const building_clock_crane_t* state = &scene->state.cranes[crane];
        const int bx = layout->base_position.x, by = state->travel_y - 8;
        const int direction = bx < BUILDING_CLOCK_WORLD_WIDTH / 2 ? 1 : -1;
        const int boom_end = direction > 0 ? layout->working_area.x + layout->working_area.width - 1 : layout->working_area.x;
        const int left = bx < boom_end ? bx : boom_end;
        fill_rect(renderer, bx - 4, by, 9, layout->base_position.y - by, COLOR_CRANE_DARK);
        fill_rect(renderer, bx - 4, by, 2, layout->base_position.y - by, COLOR_CRANE);
        fill_rect(renderer, bx + 3, by, 2, layout->base_position.y - by, COLOR_CRANE);
        set_color(renderer, COLOR_CRANE);
        for (int y = by; y + 12 < layout->base_position.y; y += 12) {
            (void)building_clock_draw_line(renderer, bx - 2, y, bx + 2, y + 6);
            (void)building_clock_draw_line(renderer, bx + 2, y + 6, bx - 2, y + 12);
        }
        fill_rect(renderer, left, by - 2, abs(boom_end - bx) + 1, 2, COLOR_CRANE);
        fill_rect(renderer, left, by + 5, abs(boom_end - bx) + 1, 2, COLOR_CRANE);
        set_color(renderer, COLOR_CRANE);
        for (int x = left; x + 12 < left + abs(boom_end - bx); x += 12) {
            (void)building_clock_draw_line(renderer, x, by + 4, x + 6, by);
            (void)building_clock_draw_line(renderer, x + 6, by, x + 12, by + 4);
        }
        fill_rect(renderer, bx - 7, by - 9, 15, 13, COLOR_CRANE);
        fill_rect(renderer, bx - 4, by - 6, 9, 6, COLOR_CRANE_DARK);
        const building_clock_point_t trolley = state->hook_position.x == 0 && state->hook_position.y == 0 ? layout->home_hook_position : state->hook_position;
        const building_clock_point_t hook = state->hook_position.x == 0 && state->hook_position.y == 0 ? trolley : crane_draw_hook(state);
        fill_rect(renderer, trolley.x - 4, by - 3, 9, 9, COLOR_CRANE_DARK);
        fill_rect(renderer, trolley.x - 3, by + 3, 7, 3, COLOR_CRANE);
        fill_rect(renderer, trolley.x - 3, by - 3, 2, 2, COLOR_STEEL);
        fill_rect(renderer, trolley.x + 2, by - 3, 2, 2, COLOR_STEEL);
        fill_rect(renderer, hook.x - 2, hook.y, 5, 4, COLOR_CRANE);
        fill_rect(renderer, bx + direction * 10 - 3, layout->base_position.y - 10, 7, 9, COLOR_CRANE_DARK);
        fill_rect(renderer, bx + direction * 10 - 2, layout->base_position.y - 9, 5, 3, COLOR_STEEL);
        if (state->returned_kits > 0U) {
            draw_load_bundle(renderer, (building_clock_point_t){state->stock_position.x, (int16_t)(state->stock_position.y - 7)}, 3U, COLOR_MASONRY_LIGHT);
        }
    }
    set_color(renderer, COLOR_LADDER);
    for (uint8_t lift = 0U; lift < world->lift_count; lift++) {
        const building_clock_lift_layout_t* layout = &world->lifts[lift];
        if (layout->stop_count == 0U) {
            continue;
        }
        (void)building_clock_draw_line(renderer, layout->x, layout->stops[0].position.y, layout->x, layout->stops[layout->stop_count - 1U].position.y);
        const uint8_t stop = scene->state.lifts[lift].current_stop_id < layout->stop_count ? scene->state.lifts[lift].current_stop_id : 0U;
        fill_rect(renderer, layout->x - 6, layout->stops[stop].position.y - 3, 13, 5, COLOR_LADDER);
    }
    for (uint8_t route = 0U; route < world->cart_route_count; route++) {
        const building_clock_cart_route_t* cart_route = &world->cart_routes[route];
        for (uint8_t stop = 1U; stop < cart_route->stop_count; stop++) {
            (void)building_clock_draw_line(renderer, cart_route->stops[stop - 1U].position.x, cart_route->stops[stop - 1U].position.y + 5, cart_route->stops[stop].position.x,
                                           cart_route->stops[stop].position.y + 5);
        }
        if (cart_route->stop_count > 0U) {
            const building_clock_cart_t* cart = &scene->state.carts[route];
            const uint8_t stop = cart->current_stop_id < cart_route->stop_count ? cart->current_stop_id : 0U;
            const uint8_t target = cart->target_stop_id < cart_route->stop_count ? cart->target_stop_id : stop;
            building_clock_point_t position = cart_route->stops[stop].position;
            position.x = (int16_t)(position.x + ((int32_t)cart_route->stops[target].position.x - position.x) * cart->route_progress_per_mille / 1000);
            fill_rect(renderer, position.x - 8, position.y - 7, 17, 4, COLOR_STEEL);
            fill_rect(renderer, position.x - 9, position.y - 10, 2, 5, COLOR_STEEL);
            fill_rect(renderer, position.x + 8, position.y - 10, 2, 5, COLOR_STEEL);
            const bool transferring = cart->operator_worker_id < scene->state.worker_count &&
                                      scene->state.workers[cart->operator_worker_id].platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_TRANSFER && cart->transfer_elapsed_ms > 0U;
            const bool unloading = transferring && cart->pickup_bay_id == BUILDING_CLOCK_INVALID_ID && cart->rubble_sacks > 0U;
            if (unloading) {
                /* E7 B: the lip tips as the real sack is released. */
                const int tilt = work_triangle(cart->transfer_elapsed_ms, BUILDING_CLOCK_CART_TRANSFER_MS, 3);
                set_color(renderer, COLOR_STEEL);
                (void)building_clock_draw_line(renderer, position.x - 8, position.y - 7, position.x + 7, position.y - 7 - tilt);
            }
            const uint8_t visible_sacks = (uint8_t)(cart->rubble_sacks - (unloading ? 1U : 0U));
            for (uint8_t sack = 0U; sack < visible_sacks; sack++) {
                draw_recovery_sack(renderer, position.x - 4 + (int)(sack % 2U) * 8, position.y - 7 - (int)(sack / 2U) * 6);
            }
            if (transferring) {
                const int progress = (int)((uint32_t)cart->transfer_elapsed_ms * 1000U / BUILDING_CLOCK_CART_TRANSFER_MS);
                int y = position.y - 9;
                /* A small service hatch, with the operator standing beside it.
                 * Cargo does not pass invisibly through the bed or girder. */
                fill_rect(renderer, position.x - 4, position.y - 7, 8, 14, COLOR_BACKGROUND);
                set_color(renderer, COLOR_STEEL);
                (void)building_clock_draw_line(renderer, position.x - 4, position.y - 5, position.x - 8, position.y + 1);
                if (cart->pickup_bay_id < world->debris_bay_count) {
                    const building_clock_rect_t bay = world->debris_bays[cart->pickup_bay_id].area;
                    const int bottom = bay.y + 8;
                    y = bottom + (y - bottom) * progress / 1000;
                    fill_rect(renderer, position.x - 1, position.y - 15, 2, 10, COLOR_STEEL);
                    fill_rect(renderer, position.x - 2, position.y - 17, 5, 4, COLOR_BOOTS);
                    /* A hand line actually lifts the sack out of the below-
                     * platform bay. It is equipment, not floating cargo. */
                    set_color(renderer, COLOR_ROPE);
                    (void)building_clock_draw_line(renderer, position.x, position.y - 14, position.x, y - 6);
                    (void)building_clock_draw_line(renderer, position.x, position.y - 14, scene->state.workers[cart->operator_worker_id].position.x + 5, position.y - 8);
                } else {
                    y += 29 * progress * progress / 1000000;
                }
                draw_recovery_sack(renderer, position.x, y);
            }
            for (int side = -1; side <= 1; side += 2) {
                fill_rect(renderer, position.x + side * 5 - 2, position.y - 3, 5, 5, COLOR_STEEL_DARK);
                fill_rect(renderer, position.x + side * 5 - 1 + ((position.x / 3) & 1), position.y - 2, 2, 2, COLOR_WORKER);
            }
        }
        /* A recovery chute at the depot-side endpoint: cargo only disappears
         * here, during the simulation's explicit unloading action. */
        if (cart_route->stop_count > 0U && world->depot_count > 0U) {
            const int left = cart_route->stops[0].position.x, right = cart_route->stops[cart_route->stop_count - 1U].position.x;
            const int x = world->depots[0].area.x < (left + right) / 2 ? left : right;
            const int y = cart_route->stops[0].position.y;
            fill_rect(renderer, x - 10, y + 8, 20, 3, COLOR_ROPE);
            fill_rect(renderer, x - 9, y + 11, 3, 10, COLOR_ROPE);
            fill_rect(renderer, x + 6, y + 11, 3, 10, COLOR_ROPE);
        }
    }
    for (uint8_t bay = 0U; bay < world->debris_bay_count; bay++) {
        const building_clock_rect_t area = world->debris_bays[bay].area;
        const building_clock_recovery_chute_t* chute = &scene->state.recovery_chutes[bay];
        const int center = area.x + (int)area.width / 2;
        const int bottom = area.y + (int)area.height - 2;
        const bool open = chute->carrying_sack && chute->elapsed_ms >= BUILDING_CLOCK_RECOVERY_CHUTE_MS / 2U;
        /* Sacks wait on a tray above a narrow gravity gate. The bottom lip is
         * the recovery collection hopper, not an unexplained disappearance. */
        fill_rect(renderer, area.x + 2, area.y + 9, (int)area.width - 4, 2, COLOR_STEEL_DARK);
        fill_rect(renderer, center - 4, area.y + 9, 8, 2, open ? COLOR_BACKGROUND : COLOR_STEEL);
        set_color(renderer, COLOR_ROPE);
        (void)building_clock_draw_line(renderer, center - 5, area.y + 11, center - 3, bottom);
        (void)building_clock_draw_line(renderer, center + 4, area.y + 11, center + 2, bottom);
        unsigned stock = scene->state.recovery_sacks[bay];
        for (uint8_t id = 0U; id < scene->state.cart_count; id++) {
            const building_clock_cart_t* cart = &scene->state.carts[id];
            if (stock > 0U && cart->pickup_bay_id == bay && cart->transfer_elapsed_ms > 0U && cart->operator_worker_id < scene->state.worker_count &&
                scene->state.workers[cart->operator_worker_id].platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_TRANSFER) {
                stock--;
            }
        }
        const unsigned visible = stock < 2U ? stock : 2U;
        for (unsigned sack = 0U; sack < visible; sack++) {
            draw_recovery_sack(renderer, center + (sack == 0U ? -8 : 8), area.y + 8);
        }
        if (chute->carrying_sack) {
            const int fall_ms = open ? chute->elapsed_ms - (int)BUILDING_CLOCK_RECOVERY_CHUTE_MS / 2 : 0;
            const int fall_duration = (int)BUILDING_CLOCK_RECOVERY_CHUTE_MS / 2;
            const int y = area.y + 8 + (bottom - area.y - 8) * fall_ms * fall_ms / (fall_duration * fall_duration);
            draw_recovery_sack(renderer, center, y);
        }
        fill_rect(renderer, center - 5, bottom, 10, 2, COLOR_STEEL);
        fill_rect(renderer, center - 3, bottom, 6, 1, COLOR_BACKGROUND);
    }
}

static inline void draw_masonry_brick(building_clock_surface_t* renderer, building_clock_rect_t brick, building_clock_draw_color_t color) {
    fill_rect(renderer, brick.x, brick.y, brick.width, brick.height, color);
    set_color(renderer, COLOR_MASONRY_DARK);
    (void)building_clock_draw_line(renderer, brick.x, brick.y + (int)brick.height - 1, brick.x + (int)brick.width - 1, brick.y + (int)brick.height - 1);
    (void)building_clock_draw_line(renderer, brick.x + (int)brick.width - 1, brick.y + 1, brick.x + (int)brick.width - 1, brick.y + (int)brick.height - 1);
    set_color(renderer, COLOR_MASONRY_LIGHT);
    (void)building_clock_draw_line(renderer, brick.x + 1, brick.y + 1, brick.x + (int)brick.width - 2, brick.y + 1);
}

static inline void draw_falling_brick(building_clock_surface_t* renderer, const building_clock_falling_brick_t* brick) {
    int angle = brick->angle_degrees;
    const bool mirror = angle < 0;
    if (mirror) {
        angle = -angle;
    }
    unsigned pose = (unsigned)(angle + 5) / 10U;
    if (pose == 0U || brick->bounds.width != 9U || brick->bounds.height != 10U) {
        draw_masonry_brick(renderer, brick->bounds, COLOR_MASONRY);
        return;
    }
    if (pose > 3U) {
        pose = 3U;
    }
    /* Three pre-rasterized 9x10 brick poses in a 14x14 cell: high nibble
     * is the left margin, low nibble the filled span. 42 read-only bytes,
     * no per-frame trigonometry, texture objects or pixel collision work.
     * Equal neighboring spans are one filled rectangle. */
    static const uint8_t spans[3][14] = {
        {0x00, 0x31, 0x37, 0x39, 0x2a, 0x29, 0x29, 0x29, 0x29, 0x1a, 0x19, 0x37, 0x91, 0x00}, /* 10 degrees */
        {0x00, 0x42, 0x36, 0x39, 0x39, 0x2a, 0x29, 0x29, 0x1a, 0x19, 0x19, 0x46, 0x72, 0x00}, /* 20 degrees */
        {0x00, 0x43, 0x45, 0x37, 0x39, 0x2b, 0x2a, 0x1a, 0x0b, 0x19, 0x37, 0x45, 0x63, 0x00}, /* 30 degrees */
    };
    const int x = brick->bounds.x + (int)brick->bounds.width / 2 - 6;
    const int y = brick->bounds.y + (int)brick->bounds.height / 2 - 7;
    building_clock_draw_rect_t rectangles[14];
    int rectangle_count = 0;
    int top_row = -1;
    int bottom_row = -1;
    for (unsigned row = 0U; row < 14U;) {
        const uint8_t span = spans[pose - 1U][row];
        const int width = span & 15U;
        if (width == 0) {
            row++;
            continue;
        }
        int left = span >> 4U;
        if (mirror) {
            left = 13 - left - width;
        }
        unsigned end = row + 1U;
        while (end < 14U && spans[pose - 1U][end] == span) {
            end++;
        }
        rectangles[rectangle_count++] = (building_clock_draw_rect_t){x + left, y + (int)row, width, (int)(end - row)};
        if (width >= 3) {
            if (top_row < 0) {
                top_row = (int)row;
            }
            bottom_row = (int)end - 1;
        }
        row = end;
    }
    set_color(renderer, COLOR_MASONRY);
    (void)building_clock_draw_fills(renderer, rectangles, rectangle_count);
    for (unsigned edge = 0U; edge < 2U; edge++) {
        const int row = edge == 0U ? top_row : bottom_row;
        if (row < 0) {
            continue;
        }
        const uint8_t span = spans[pose - 1U][row];
        const int width = span & 15U;
        const int left = mirror ? 13 - (span >> 4U) - width : span >> 4U;
        fill_rect(renderer, x + left + 1, y + row, width - 2, 1, edge == 0U ? COLOR_MASONRY_LIGHT : COLOR_MASONRY_DARK);
    }
}

static inline void draw_section_at_position(building_clock_surface_t* renderer, building_clock_rect_t envelope, uint8_t numeral, building_clock_section_kind_t kind, building_clock_point_t center,
                                            uint16_t progress_per_mille, building_clock_draw_color_t color) {
    building_clock_rect_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
    const uint8_t brick_count = building_clock_section_visible_bricks(envelope, numeral, kind, bricks);
    const building_clock_point_t origin = building_clock_rect_center(building_clock_section_bounds(envelope, kind));
    uint8_t visible_count = (uint8_t)(((uint32_t)brick_count * progress_per_mille + 999U) / 1000U);
    if (visible_count > brick_count) {
        visible_count = brick_count;
    }
    for (uint8_t brick_id = 0U; brick_id < visible_count; brick_id++) {
        bricks[brick_id].x = (int16_t)(bricks[brick_id].x + center.x - origin.x);
        bricks[brick_id].y = (int16_t)(bricks[brick_id].y + center.y - origin.y);
        draw_masonry_brick(renderer, bricks[brick_id], color);
    }
}

static inline void draw_structure(building_clock_surface_t* renderer, building_clock_rect_t envelope, const building_clock_digit_structure_t* structure, bool incoming) {
    for (uint8_t index = 0U; index < structure->section_count; index++) {
        const building_clock_section_state_t* section = &structure->sections[index];
        if (section->status == BUILDING_CLOCK_SECTION_ABSENT || (section->status == BUILDING_CLOCK_SECTION_STAGED && section->progress_per_mille == 0U) ||
            section->status == BUILDING_CLOCK_SECTION_FALLING || section->status == BUILDING_CLOCK_SECTION_DEBRIS ||
            (section->status == BUILDING_CLOCK_SECTION_IN_TRANSIT && section->progress_per_mille == 0U)) {
            continue;
        }
        building_clock_draw_color_t color = COLOR_MASONRY;
        if (section->status == BUILDING_CLOCK_SECTION_FAILED) {
            color = COLOR_MASONRY_DARK;
        } else if (incoming && section->status == BUILDING_CLOCK_SECTION_PLACED) {
            color = COLOR_MASONRY_LIGHT;
        }
        const uint16_t progress = section->progress_per_mille;
        const building_clock_point_t center = building_clock_rect_center(building_clock_section_bounds(envelope, section->kind));
        draw_section_at_position(renderer, envelope, structure->numeral, section->kind, center, progress, color);
    }
}

static inline void draw_load_bundle(building_clock_surface_t* renderer, building_clock_point_t position, uint8_t count, building_clock_draw_color_t color) {
    for (uint8_t brick = 0U; brick < count; brick++) {
        const building_clock_rect_t bounds = {
            .x = (int16_t)(position.x - 7 + (int)(brick % 2U) * 8),
            .y = (int16_t)(position.y - (int)(brick / 2U) * 6),
            .width = 7,
            .height = 5,
        };
        draw_masonry_brick(renderer, bounds, color);
    }
}

#include "building_clock_carry_art.inc"
#include "building_clock_sack_art.inc"

static inline void draw_crane_sling_strand(building_clock_surface_t* renderer, building_clock_point_t top, building_clock_point_t bottom, unsigned progress, bool from_bottom) {
    if (progress == 0U)
        return;
    const building_clock_point_t start = from_bottom && progress < 1000U ? bottom : top;
    building_clock_point_t end = from_bottom && progress < 1000U ? top : bottom;
    if (progress < 1000U) {
        end.x = (int16_t)(start.x + (end.x - start.x) * (int)progress / 1000);
        end.y = (int16_t)(start.y + (end.y - start.y) * (int)progress / 1000);
    }
    set_color(renderer, COLOR_ROPE);
    (void)building_clock_draw_line(renderer, start.x, start.y, end.x, end.y);
}

static inline void draw_suspended_crane_load(building_clock_surface_t* renderer, const building_clock_crane_t* crane, const building_clock_load_t* load, unsigned sling_progress, bool from_bottom) {
    const bool paired = load->companion_load_id < BUILDING_CLOCK_MAX_LOADS;
    const int sway = crane_cargo_sway(crane);
    const building_clock_point_t hook = crane_draw_hook(crane);
    const int suspension = crane->hook_position.y - crane->travel_y + 18;
    const int rise = suspension > 0 ? sway * sway / (2 * suspension) : 0;
    const int x = load->position.x + (paired ? 3 : 0) + sway, y = load->position.y - rise;
    const int columns = paired ? 3 : 2, count = paired ? 6 : 3;
    for (int brick = 0; brick < count; brick++) {
        draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x - columns * 4 + brick % columns * 8), (int16_t)(y - brick / columns * 6), 7U, 5U}, COLOR_MASONRY_LIGHT);
    }
    fill_rect(renderer, x - columns * 4 - 1, y + 5, columns * 8 + 1, 2, COLOR_BOOTS);
    const building_clock_point_t top = {hook.x, (int16_t)(hook.y + 2)};
    draw_crane_sling_strand(renderer, top, (building_clock_point_t){(int16_t)(x - columns * 4), (int16_t)(y + 5)}, sling_progress, from_bottom);
    draw_crane_sling_strand(renderer, top, (building_clock_point_t){(int16_t)(x + columns * 4 - 1), (int16_t)(y + 5)}, sling_progress, from_bottom);
}

static inline void draw_released_crane_slings(building_clock_surface_t* renderer, building_clock_point_t position, bool paired, unsigned age_ms) {
    /* Selected E2 D: the top is freed first, a small elastic flick precedes
     * gravity, and the strand settles behind the pallet. No retained physics. */
    if (age_ms >= 520U)
        return;
    const int columns = paired ? 3 : 2, center_x = position.x + (paired ? 3 : 0), bottom_y = position.y + 5;
    set_color(renderer, COLOR_ROPE);
    for (int side = -1; side <= 1; side += 2) {
        const int bottom_x = center_x + (side < 0 ? -columns * 4 : columns * 4 - 1);
        int last_x = bottom_x, last_y = bottom_y;
        for (unsigned point = 1U; point <= 16U; point++) {
            const unsigned q = point * 1000U / 16U;
            const unsigned arrival = (1000U - q) * 120U / 1000U;
            const unsigned elapsed = age_ms > arrival ? age_ms - arrival : 0U;
            if (elapsed >= 400U)
                break;
            const unsigned p = elapsed * 1000U / 400U;
            const int recoil = crane_half_swing(p);
            const int bend = side * 2 * recoil * (int)q / 1000000;
            const int x = bottom_x + (position.x - bottom_x) * (int)q * (1000 - (int)p) / 1000000 + bend;
            const int drop = 12 * (int)p * (int)p / 1000000, lift = 3 * recoil / 1000;
            const int y = bottom_y - (12 - drop + lift) * (int)q / 1000;
            (void)building_clock_draw_line(renderer, last_x, last_y, x, y);
            last_x = x;
            last_y = y;
        }
    }
}

static inline void draw_loads(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    /* The hoist works outboard of the girder fronts, not in the workers'
     * walking plane. Keep its taut cable visible across foreground masonry. */
    for (uint8_t id = 0U; id < scene->state.crane_count; id++) {
        const building_clock_crane_t* crane = &scene->state.cranes[id];
        const building_clock_point_t hook = crane_draw_hook(crane);
        /* One foreground cable path for every phase, including idle/retract.
         * Do not inherit the mast or load's drawing color. */
        set_color(renderer, COLOR_LADDER);
        (void)building_clock_draw_line(renderer, crane->hook_position.x, crane->travel_y - 4, hook.x, hook.y);
        fill_rect(renderer, hook.x - 2, hook.y, 5, 3, COLOR_CRANE);
    }
    for (uint8_t load_id = 0U; load_id < BUILDING_CLOCK_MAX_LOADS; load_id++) {
        const building_clock_load_t* load = &scene->state.loads[load_id];
        if (load->status != BUILDING_CLOCK_LOAD_STAGED && load->status != BUILDING_CLOCK_LOAD_CARRIED && load->status != BUILDING_CLOCK_LOAD_SUSPENDED && load->status != BUILDING_CLOCK_LOAD_LANDED) {
            continue;
        }
        if (load->status == BUILDING_CLOCK_LOAD_CARRIED && load->carrier_worker_id < scene->state.worker_count && scene->state.workers[load->carrier_worker_id].carried_load_id == load_id &&
            two_handed_carry(scene, load->carrier_worker_id)) {
            continue; /* Draw joined basket/hands in front of this worker's torso. */
        }
        if (load->status == BUILDING_CLOCK_LOAD_LANDED) {
            fill_rect(renderer, load->position.x - 7, load->position.y + 5, 14, 2, COLOR_STEEL);
            fill_rect(renderer, load->position.x - 6, load->position.y + 7, 2, 2, COLOR_STEEL);
            fill_rect(renderer, load->position.x + 5, load->position.y + 7, 2, 2, COLOR_STEEL);
        }
        if (load->status == BUILDING_CLOCK_LOAD_SUSPENDED && load->machinery_id < scene->state.crane_count) {
            const building_clock_crane_t* crane = &scene->state.cranes[load->machinery_id];
            if (crane->suspended_load_id != load_id) {
                continue; /* One joined sling, not two overlapping pallets. */
            }
            draw_suspended_crane_load(renderer, crane, load, crane_sling_progress(crane, scene->state.elapsed_ms), false);
            continue;
        }
        building_clock_point_t position = load->position;
        if (load->status == BUILDING_CLOCK_LOAD_CARRIED && load->carrier_worker_id < scene->state.worker_count && scene->state.workers[load->carrier_worker_id].state != BUILDING_CLOCK_WORKER_HAMMER) {
            const building_clock_point_t logical = scene->state.workers[load->carrier_worker_id].position;
            const building_clock_point_t presented = scene->worker_presentation_positions[load->carrier_worker_id];
            position.x = (int16_t)(position.x + presented.x - logical.x);
            position.y = (int16_t)(position.y + presented.y - logical.y);
        }
        const building_clock_draw_color_t color = load->status == BUILDING_CLOCK_LOAD_CARRIED ? COLOR_MASONRY_LIGHT : COLOR_MASONRY;
        uint8_t visible = (uint8_t)load->quantity;
        if (load->placement_progress_per_mille > 0U) {
            visible = (uint8_t)(((uint32_t)visible * (1000U - load->placement_progress_per_mille) + 999U) / 1000U);
        }
        if (load->status == BUILDING_CLOCK_LOAD_CARRIED && load->carrier_worker_id < scene->state.worker_count) {
            const building_clock_worker_t* carrier = &scene->state.workers[load->carrier_worker_id];
            const building_clock_point_t p = scene->worker_presentation_positions[load->carrier_worker_id];
            if (carrier->balance.duration_ms == 0U && staging_work_pose(scene, load->carrier_worker_id) && carrier->carried_load_id < BUILDING_CLOCK_MAX_LOADS) {
                draw_load_bundle(renderer, staging_load_position(scene, load->carrier_worker_id, load_id), visible > 4U ? 4U : visible, color);
                continue;
            }
            /* A kit is a brick basket, not a huge prefabricated bar obscuring
             * its carrier. During placement one brick is visibly at the hand. */
            const building_clock_job_t* action = carrier->current_job_id < BUILDING_CLOCK_MAX_JOBS ? &scene->state.jobs[carrier->current_job_id] : NULL;
            if (carrier->balance.duration_ms == 0U && carrier->state == BUILDING_CLOCK_WORKER_HAMMER && carrier->rope.phase == BUILDING_CLOCK_ROPE_WORK && action != NULL &&
                action->kind == BUILDING_CLOCK_JOB_PLACE_SECTION && action->subject.digit_id == load->digit_id && action->subject.section_id == load->section_id) {
                /* The placing hand below carries this brick to its joint. */
                continue;
            } else {
                const int side = carrier->state == BUILDING_CLOCK_WORKER_CLIMB ? -1 : (carrier->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1);
                const int bx = p.x + side * 7;
                fill_rect(renderer, bx - 5, p.y - 10, 11, 7, COLOR_BOOTS);
                fill_rect(renderer, bx - 5, p.y - 10, 11, 1, COLOR_ROPE);
                for (uint8_t brick = 0U; brick < (visible > 2U ? 2U : visible); brick++) {
                    draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(bx - 4 + (int)brick * 5), (int16_t)(p.y - 12), 5U, 4U}, color);
                }
                for (int x = bx - 3; x <= bx + 3; x += 3)
                    fill_rect(renderer, x, p.y - 8, 1, 4, COLOR_ROPE);
            }
        } else {
            draw_load_bundle(renderer, position, visible > 4U ? 4U : visible, color);
            fill_rect(renderer, position.x - 8, position.y + 5, 17, 2, COLOR_BOOTS);
        }
    }
    for (uint8_t id = 0U; id < scene->state.crane_count; id++) {
        const building_clock_crane_t* crane = &scene->state.cranes[id];
        if (crane->load_released_ms != 0U && scene->state.elapsed_ms >= crane->load_released_ms && scene->state.elapsed_ms - crane->load_released_ms < 520U) {
            draw_released_crane_slings(renderer, crane->released_load_position, crane->released_load_paired, (unsigned)(scene->state.elapsed_ms - crane->load_released_ms));
        }
        if (crane->status != BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION || crane->abort_requested) {
            continue;
        }
        const int x = crane->delivery_position.x, y = crane->delivery_position.y + 16;
        fill_rect(renderer, x - 12, y - 1, 25, 2, COLOR_STEEL_DARK);
        fill_rect(renderer, x - 10, y - 3, 3, 3, COLOR_STEEL);
        fill_rect(renderer, x + 8, y - 3, 3, 3, COLOR_STEEL);
    }
}

static inline void draw_digits(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, bool debug) {
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_rect_t envelope = scene->world->digit_work_areas[digit].envelope;
        draw_structure(renderer, envelope, &scene->state.digits[digit].outgoing, false);
        draw_structure(renderer, envelope, &scene->state.digits[digit].incoming, true);
        if (debug && scene->state.digits[digit].lifecycle != BUILDING_CLOCK_DIGIT_STABLE) {
            draw_text(renderer, envelope.x, envelope.y - 10, 1, COLOR_TEXT, lifecycle_name(scene->state.digits[digit].lifecycle));
        }
    }
    const building_clock_rect_t colon = scene->world->colon_envelope;
    const building_clock_draw_color_t colon_color = scene->state.elapsed_ms % 1000U < 500U ? COLOR_MASONRY : COLOR_MASONRY_DARK;
    fill_rect(renderer, colon.x + colon.width / 2 - 4, colon.y + colon.height / 3 - 4, 8, 8, colon_color);
    fill_rect(renderer, colon.x + colon.width / 2 - 4, colon.y + 2 * colon.height / 3 - 4, 8, 8, colon_color);
}

static inline void draw_falling_and_debris(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, bool show_trajectories) {
    for (uint8_t index = 0U; index < scene->state.falling_section_count; index++) {
        const building_clock_falling_section_t* section = &scene->state.falling_sections[index];
        if (section->source_digit_id >= BUILDING_CLOCK_DIGIT_COUNT) {
            continue;
        }
        if (show_trajectories) {
            set_color(renderer, COLOR_MASONRY_DARK);
            (void)building_clock_draw_line(renderer, section->start_position.x, section->start_position.y, section->landing_position.x, section->landing_position.y);
            outline_rect(renderer, (building_clock_rect_t){.x = (int16_t)(section->landing_position.x - 3), .y = (int16_t)(section->landing_position.y - 2), .width = 7, .height = 4}, COLOR_DEBUG);
        }
        const building_clock_rect_t envelope = scene->world->digit_work_areas[section->source_digit_id].envelope;
        building_clock_falling_brick_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
        const uint8_t count = building_clock_falling_bricks(envelope, scene->world->digit_work_areas[section->source_digit_id].collapse_catch_area, section, bricks);
        for (uint8_t brick = 0U; brick < count; brick++) {
            draw_falling_brick(renderer, &bricks[brick]);
        }
    }
    for (uint8_t index = 0U; index < BUILDING_CLOCK_MAX_DEBRIS_PIECES; index++) {
        const building_clock_debris_t* debris = &scene->state.debris[index];
        if (debris->status == BUILDING_CLOCK_DEBRIS_UNUSED || debris->status == BUILDING_CLOCK_DEBRIS_CLEARED || debris->status == BUILDING_CLOCK_DEBRIS_CARRIED) {
            continue;
        }
        if (debris->status == BUILDING_CLOCK_DEBRIS_RECOVERABLE) {
            draw_recovery_sack(renderer, debris->position.x, debris->position.y);
            continue;
        }
        if (debris->masonry_progress_per_mille > 0U && debris->source_digit_id < BUILDING_CLOCK_DIGIT_COUNT) {
            const building_clock_digit_work_area_t* area = &scene->world->digit_work_areas[debris->source_digit_id];
            building_clock_rect_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
            const uint8_t count = building_clock_debris_bricks(area->envelope, area->collapse_catch_area, debris, bricks);
            for (uint8_t brick = 0U; brick < count; brick++) {
                draw_masonry_brick(renderer, bricks[brick], COLOR_MASONRY);
            }
            continue;
        }
        draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(debris->position.x - 5), (int16_t)(debris->position.y - 3), 7U, 4U}, COLOR_MASONRY);
        fill_rect(renderer, debris->position.x + 2, debris->position.y - 1, 4, 3, COLOR_MASONRY_DARK);
    }
}

static inline void draw_temp_structures(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    for (uint8_t index = 0U; index < BUILDING_CLOCK_MAX_TEMP_STRUCTURES; index++) {
        const building_clock_temp_structure_t* state = &scene->state.temp_structures[index];
        if (state->status == BUILDING_CLOCK_TEMP_STRUCTURE_UNUSED || state->attachment_set_id >= scene->world->temp_attachment_set_count) {
            continue;
        }
        const building_clock_temp_attachment_set_t* attachment = &scene->world->temp_attachment_sets[state->attachment_set_id];
        if (attachment->anchor_count < 2U) {
            continue;
        }
        const int x = attachment->anchors[0].x;
        const int full_top = attachment->anchors[0].y;
        const int bottom = attachment->anchors[attachment->anchor_count - 1U].y;
        const int top = bottom - (int)((uint32_t)(bottom - full_top) * state->progress_per_mille / 1000U);
        if (state->progress_per_mille == 0U) {
            fill_rect(renderer, x - 7, bottom - 3, 14, 3, COLOR_LADDER);
            continue;
        }
        if (attachment->kind == BUILDING_CLOCK_TEMP_STRUCTURE_LADDER) {
            fill_rect(renderer, x - 4, top, 2, bottom - top + 1, COLOR_LADDER);
            fill_rect(renderer, x + 3, top, 2, bottom - top + 1, COLOR_LADDER);
            for (int y = top + 3; y < bottom; y += 7) {
                fill_rect(renderer, x - 3, y, 7, 2, COLOR_LADDER);
            }
        } else {
            /* Horizontal decks on an explicit yellow climbing ladder, not
             * vertical blue girders that look like another kind of route. */
            fill_rect(renderer, x - 4, top, 2, bottom - top + 1, COLOR_LADDER);
            fill_rect(renderer, x + 3, top, 2, bottom - top + 1, COLOR_LADDER);
            for (uint8_t anchor = 0U; anchor < attachment->anchor_count; anchor++) {
                const int deck_y = attachment->anchors[anchor].y;
                if (deck_y < top) {
                    continue;
                }
                fill_rect(renderer, x - 8, deck_y - 2, 17, 4, COLOR_STEEL);
            }
            for (int y = top + 4; y < bottom; y += 7) {
                fill_rect(renderer, x - 3, y, 7, 2, COLOR_LADDER);
            }
        }
    }
}

/* Discrete animation comes only from semantic time/position. Pausing or taking
 * extra screenshots cannot advance a pose or consume simulation randomness. */
static inline unsigned worker_frame(const building_clock_scene_snapshot_t* scene, const building_clock_worker_t* worker, uint8_t id) {
    if (worker->reserved_edge_id < scene->world->navigation.edge_count || worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_WALK_OUT ||
        worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_RETURN || worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_APPROACH ||
        worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_PUSH || worker->rope.phase == BUILDING_CLOCK_ROPE_DESCEND || worker->rope.phase == BUILDING_CLOCK_ROPE_ASCEND ||
        worker->rope.phase == BUILDING_CLOCK_ROPE_SHIFT || (worker->site_activity != BUILDING_CLOCK_UPKEEP_NONE && worker->state == BUILDING_CLOCK_WORKER_WALK)) {
        return (unsigned)((abs(worker->position.x) + abs(worker->position.y)) / 3) % 8U;
    }
    if (worker->site_activity != BUILDING_CLOCK_UPKEEP_NONE) {
        return (unsigned)(worker->site_elapsed_ms / 110U + id * 3U) % 8U;
    }
    return (unsigned)(scene->state.elapsed_ms / 110U + id * 3U) % 8U;
}

static inline void draw_rope_equipment(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, uint8_t id) {
    const building_clock_worker_t* worker = &scene->state.workers[id];
    if (worker->rope.phase == BUILDING_CLOCK_ROPE_NONE) {
        return;
    }
    const int x = worker->position.x, y = worker->position.y;
    const int ax = worker->rope.anchor.x, ay = worker->rope.anchor.y;
    /* The builder controls a harness ascender/descender and travelling clamp.
     * Any nearby winch helper is optional and follows actual rope movement. */
    fill_rect(renderer, ax - 5, ay - 5, 11, 3, COLOR_STEEL);
    fill_rect(renderer, ax - 5, ay - 2, 2, 6, COLOR_STEEL_DARK);
    fill_rect(renderer, ax + 4, ay - 2, 2, 6, COLOR_STEEL_DARK);
    fill_rect(renderer, ax - 2, ay, 5, 5, COLOR_BOOTS);
    fill_rect(renderer, ax, ay + 1, 1, 2, COLOR_LADDER);
    set_color(renderer, COLOR_ROPE);
    (void)building_clock_draw_line(renderer, ax, ay + 4, x, y - 5);
    fill_rect(renderer, x - 5, y - 5, 11, 2, COLOR_ROPE);
    fill_rect(renderer, x - 1, y - 8, 3, 5, COLOR_STEEL);
    for (uint8_t tender = 0U; tender < scene->state.worker_count; tender++) {
        if (scene->state.workers[tender].tended_builder_id == id && worker->rope.moved_vertically && scene->state.workers[tender].state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY &&
            scene->worker_presentation_positions[tender].y == ay) {
            const building_clock_point_t p = scene->worker_presentation_positions[tender];
            set_color(renderer, COLOR_ROPE);
            (void)building_clock_draw_line(renderer, p.x + 7, p.y - 5, ax, ay + 2);
            fill_rect(renderer, p.x + 3, p.y - 7, 9, 6, COLOR_BOOTS);
            fill_rect(renderer, p.x + 4, p.y - 6, 7, 2, COLOR_ROPE);
            const int crank = (int)worker_frame(scene, &scene->state.workers[tender], tender);
            draw_limb(renderer, p.x + 7, p.y - 4, p.x + 7 + (crank < 4 ? 3 : -3), p.y - 4 + (crank % 4 < 2 ? -3 : 3), COLOR_LADDER);
        }
    }
}

static inline bool carrying_upkeep_tool(const building_clock_worker_t* worker) {
    return worker->site_activity >= BUILDING_CLOCK_UPKEEP_SWEEP && worker->site_activity <= BUILDING_CLOCK_UPKEEP_CHECK_TOOLS && worker->site_phase >= BUILDING_CLOCK_UPKEEP_APPROACH;
}

static inline bool toolbox_handle_carry(const building_clock_worker_t* worker) {
    return carrying_upkeep_tool(worker) && worker->state == BUILDING_CLOCK_WORKER_WALK && worker->presence == BUILDING_CLOCK_WORKER_PRESENT && worker->balance.duration_ms == 0U &&
           worker->rope.phase == BUILDING_CLOCK_ROPE_NONE;
}

static inline bool folded_wait_pose(const building_clock_worker_t* worker) {
    return worker->state == BUILDING_CLOCK_WORKER_WAIT && worker->presence == BUILDING_CLOCK_WORKER_PRESENT && worker->balance.duration_ms == 0U && worker->rope.phase == BUILDING_CLOCK_ROPE_NONE &&
           worker->carried_load_id >= BUILDING_CLOCK_MAX_LOADS && worker->carried_debris_id >= BUILDING_CLOCK_MAX_DEBRIS_PIECES && !carrying_upkeep_tool(worker);
}

static inline bool rope_reel_pose(const building_clock_worker_t* worker) {
    return worker->presence == BUILDING_CLOCK_WORKER_PRESENT && worker->balance.duration_ms == 0U && worker->state == BUILDING_CLOCK_WORKER_WALK &&
           (worker->rope.phase == BUILDING_CLOCK_ROPE_ALIGN || worker->rope.phase == BUILDING_CLOCK_ROPE_SHIFT);
}

static inline bool rope_long_pull_pose(const building_clock_worker_t* worker) {
    return worker->presence == BUILDING_CLOCK_WORKER_PRESENT && worker->balance.duration_ms == 0U && worker->state == BUILDING_CLOCK_WORKER_CLIMB &&
           (worker->rope.phase == BUILDING_CLOCK_ROPE_DESCEND || worker->rope.phase == BUILDING_CLOCK_ROPE_ASCEND);
}

static inline int rope_pull_stroke(const building_clock_worker_t* worker) {
    static const int8_t pull[8] = {0, 1, 2, 3, 4, 3, 2, 1};
    return pull[(unsigned)(abs(worker->position.y - worker->rope.anchor.y) / 3) % 8U];
}

static inline void draw_toolbox(building_clock_surface_t* renderer, int x, int y, bool open) {
    fill_rect(renderer, x - 5, y - 5, 11, 5, COLOR_BOOTS);
    fill_rect(renderer, x - 4, y - 4, 9, 2, COLOR_MASONRY);
    fill_rect(renderer, x - 2, y - 7, 5, 1, COLOR_STEEL);
    fill_rect(renderer, x - 2, y - 6, 1, 2, COLOR_STEEL);
    fill_rect(renderer, x + 2, y - 6, 1, 2, COLOR_STEEL);
    if (open) {
        fill_rect(renderer, x - 5, y - 9, 10, 2, COLOR_MASONRY_DARK);
        fill_rect(renderer, x - 3, y - 5, 1, 3, COLOR_WORKER);
        fill_rect(renderer, x, y - 6, 3, 1, COLOR_STEEL);
    }
}

static inline void draw_upkeep_stations(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    for (uint8_t id = 0U; id < scene->world->platform_count; id++) {
        const building_clock_upkeep_station_t* station = &scene->state.upkeep[id];
        if (!station->enabled) {
            continue;
        }
        const int x = station->home.x, y = station->home.y;
        /* A low tool tray and flask, not another big decorative structure. */
        fill_rect(renderer, x - 9, y - 2, 23, 2, COLOR_ROPE);
        fill_rect(renderer, x + 9, y - 8, 3, 6, COLOR_STEEL);
        fill_rect(renderer, x + 9, y - 9, 3, 1, COLOR_WORKER);
        fill_rect(renderer, x + 13, y - 4, 3, 2, COLOR_WORKER);
        const uint8_t owner = station->owner_worker_id;
        if (owner >= scene->state.worker_count || !carrying_upkeep_tool(&scene->state.workers[owner])) {
            draw_toolbox(renderer, station->tool_position.x, station->tool_position.y, false);
        }
        for (unsigned patch = 0U; patch < 3U; patch++) {
            if ((station->dust_mask & (1U << patch)) != 0U) {
                const int px = scene->world->platforms[id].x_end - 24 - (int)patch * 13;
                fill_rect(renderer, px - 3, y - 1, 3, 1, COLOR_BOOTS);
                fill_rect(renderer, px + 2, y - 2, 2, 2, COLOR_ROPE);
            }
        }
        /* A chalk inspection mark is the lasting result of a completed round. */
        if (station->rounds_completed > 0U) {
            fill_rect(renderer, x + 19, y + 3, 1, 2, COLOR_WORKER);
            fill_rect(renderer, x + 20, y + 4, 3, 1, COLOR_WORKER);
        }
    }
}

/* Breaks already occupy four seconds in the simulation. Sample that clock,
 * not wall time: redraws neither create particles nor advance a gesture. Tea
 * at the shared bench uses a reusable cup and keeps its separate animation. */
typedef struct {
    int hand_x, hand_y;
    int elbow_x, elbow_y;
} break_pose_t;

static inline uint32_t break_elapsed_ms(const building_clock_worker_t* worker) {
    /* The first ambient slot starts after the existing one-second idle delay.
     * Fit the gesture into that three-second slot instead of skipping its
     * opening motion. Later slots retain their normal four-second timing. */
    if (worker->behavior_timer_ms < 4000U)
        return worker->behavior_timer_ms < 1000U ? 0U : (worker->behavior_timer_ms - 1000U) * 4U / 3U;
    return worker->behavior_timer_ms % 4000U;
}

static inline break_pose_t blend_break_pose(break_pose_t from, break_pose_t to, uint32_t elapsed, uint32_t duration) {
    const int t = (int)elapsed, end = (int)duration;
    return (break_pose_t){from.hand_x + (to.hand_x - from.hand_x) * t / end, from.hand_y + (to.hand_y - from.hand_y) * t / end, from.elbow_x + (to.elbow_x - from.elbow_x) * t / end,
                          from.elbow_y + (to.elbow_y - from.elbow_y) * t / end};
}

static inline break_pose_t break_pose(building_clock_worker_state_kind_t state, uint32_t ms) {
    /* Normal-size little arms gesture near the body. The bottle has its own
     * nearby position: never stretch the forearm to meet the prop. */
    const break_pose_t lowered = {6, -6, 5, -6};
    const break_pose_t raised = {7, -12, 7, -8};
    const break_pose_t windup = {3, -17, 5, -13};
    const break_pose_t released = {-4, -10, -1, -9};
    if (state == BUILDING_CLOCK_WORKER_SMOKE) {
        const uint32_t puff = ms < 2000U ? ms : ms - 1750U;
        const uint32_t lift = puff < 350U ? 0U : puff < 650U ? puff - 350U : puff < 1050U ? 300U : puff < 1400U ? (1400U - puff) * 300U / 350U : 0U;
        return blend_break_pose(lowered, (break_pose_t){5, -11, 7, -8}, lift, 300U);
    }
    if (ms < 500U)
        return blend_break_pose(lowered, raised, ms, 500U);
    if (ms < 1400U)
        return raised;
    if (ms < BUILDING_CLOCK_BOTTLE_THROW_START_MS)
        return blend_break_pose(raised, lowered, ms - 1400U, 250U);
    const uint32_t swing_start = BUILDING_CLOCK_BOTTLE_THROW_START_MS + BUILDING_CLOCK_BOTTLE_WINDUP_MS;
    if (ms < swing_start)
        return blend_break_pose(lowered, windup, ms - BUILDING_CLOCK_BOTTLE_THROW_START_MS, BUILDING_CLOCK_BOTTLE_WINDUP_MS);
    if (ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS)
        return blend_break_pose(windup, released, ms - swing_start, BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS);
    if (ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS + 450U)
        return blend_break_pose(released, lowered, ms - BUILDING_CLOCK_BOTTLE_RELEASE_MS, 450U);
    return lowered;
}

static inline building_clock_point_t held_bottle_position(uint32_t ms) {
    int x = 6, y = -6;
    const uint32_t swing_start = BUILDING_CLOCK_BOTTLE_THROW_START_MS + BUILDING_CLOCK_BOTTLE_WINDUP_MS;
    if (ms < 500U) {
        x += (int)ms * 8 / 500;
        y -= (int)ms * 12 / 500;
    } else if (ms < 1400U) {
        x = 14;
        y = -18;
    } else if (ms < BUILDING_CLOCK_BOTTLE_THROW_START_MS) {
        x = 14 - (int)(ms - 1400U) * 8 / 250;
        y = -18 + (int)(ms - 1400U) * 12 / 250;
    } else if (ms < swing_start) {
        x -= (int)(ms - BUILDING_CLOCK_BOTTLE_THROW_START_MS) * 4 / (int)BUILDING_CLOCK_BOTTLE_WINDUP_MS;
        y -= (int)(ms - BUILDING_CLOCK_BOTTLE_THROW_START_MS) * 16 / (int)BUILDING_CLOCK_BOTTLE_WINDUP_MS;
    } else {
        x = 2 - (int)(ms - swing_start) * 12 / (int)BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS;
        y = -22 + (int)(ms - swing_start) * 5 / (int)BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS;
    }
    return (building_clock_point_t){(int16_t)x, (int16_t)y};
}

static inline building_clock_point_t forward_bottle_position(uint32_t ms, unsigned style) {
    if (ms < BUILDING_CLOCK_BOTTLE_THROW_START_MS)
        return held_bottle_position(ms);
    /* A compact backswing followed by a quick forward flick. Study variants
     * change only the nearby gesture, never the character's arm length. */
    const int back = 1 + (int)(style % 3U);
    const int height = 18 + (int)(style / 3U);
    const uint32_t swing = BUILDING_CLOCK_BOTTLE_THROW_START_MS + BUILDING_CLOCK_BOTTLE_WINDUP_MS;
    if (ms < swing) {
        const int t = (int)(ms - BUILDING_CLOCK_BOTTLE_THROW_START_MS);
        return (building_clock_point_t){(int16_t)(6 - t * (6 + back) / (int)BUILDING_CLOCK_BOTTLE_WINDUP_MS), (int16_t)(-6 - t * (height - 6) / (int)BUILDING_CLOCK_BOTTLE_WINDUP_MS)};
    }
    const int t = (int)(ms - swing);
    return (building_clock_point_t){(int16_t)(-back + t * (10 + back) / (int)BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS),
                                    (int16_t)(-height + t * (height - 17) / (int)BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS)};
}

static inline break_pose_t forward_throw_pose(uint32_t ms) {
    if (ms < BUILDING_CLOCK_BOTTLE_THROW_START_MS)
        return break_pose(BUILDING_CLOCK_WORKER_DRINK, ms);
    const break_pose_t low = {6, -6, 5, -6}, back = {-3, -9, -1, -8}, release = {7, -11, 5, -10};
    const uint32_t swing = BUILDING_CLOCK_BOTTLE_THROW_START_MS + BUILDING_CLOCK_BOTTLE_WINDUP_MS;
    if (ms < swing)
        return blend_break_pose(low, back, ms - BUILDING_CLOCK_BOTTLE_THROW_START_MS, BUILDING_CLOCK_BOTTLE_WINDUP_MS);
    if (ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS)
        return blend_break_pose(back, release, ms - swing, BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS);
    if (ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS + 450U)
        return blend_break_pose(release, low, ms - BUILDING_CLOCK_BOTTLE_RELEASE_MS, 450U);
    return low;
}

static inline building_clock_point_t tossed_bottle_position(building_clock_point_t origin, int direction, uint32_t ms) {
    return building_clock_bottle_position(origin, direction, ms);
}

typedef building_clock_bottle_landing_t bottle_landing_t;

static inline bottle_landing_t tossed_bottle_landing(const building_clock_world_t* world, building_clock_point_t origin, int direction) {
    return building_clock_bottle_landing(world, origin, direction);
}

static inline void draw_bottle(building_clock_surface_t* renderer, int x, int y, unsigned pose, int direction) {
    static const int8_t necks[8][2] = {{0, -1}, {-1, -1}, {-1, 0}, {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}};
    const int dx = necks[pose % 8U][0] * direction, dy = necks[pose % 8U][1];
    if (dx == 0) {
        fill_rect(renderer, x - 1, y - 3, 3, 6, COLOR_BOTTLE);
        fill_rect(renderer, x, y + dy * 4 - (dy < 0 ? 1 : 0), 1, 2, COLOR_BOTTLE);
        fill_rect(renderer, x - 1, y, 3, 2, COLOR_BOTTLE_LABEL);
    } else if (dy == 0) {
        fill_rect(renderer, x - 3, y - 1, 6, 3, COLOR_BOTTLE);
        fill_rect(renderer, x + dx * 4 - (dx < 0 ? 1 : 0), y, 2, 1, COLOR_BOTTLE);
        fill_rect(renderer, x, y - 1, 2, 3, COLOR_BOTTLE_LABEL);
    } else {
        /* Overlapping 3x3 blocks preserve the bottle's cross-section at 45
         * degrees. A thin line makes it look like a disappearing matchstick. */
        for (int part = -1; part <= 1; part++)
            fill_rect(renderer, x + dx * part - 1, y + dy * part - 1, 3, 3, COLOR_BOTTLE);
        fill_rect(renderer, x + dx * 3 - (dx < 0 ? 1 : 0), y + dy * 3 - (dy < 0 ? 1 : 0), 2, 2, COLOR_BOTTLE);
        fill_rect(renderer, x, y, 2, 2, COLOR_BOTTLE_LABEL);
    }
}

static inline building_clock_point_t pouring_drop_position(uint32_t elapsed_ms, unsigned drop, int direction) {
    const int t = (int)((elapsed_ms + drop * 90U) % 360U);
    return (building_clock_point_t){(int16_t)(direction * (10 - (t * 7 + 180) / 360)), (int16_t)(-14 + (t * 3 + 180) / 360)};
}

static inline building_clock_point_t rolling_bottle_fragment(building_clock_point_t landing, int direction, uint32_t elapsed_ms, unsigned fragment) {
    const int age = (int)elapsed_ms;
    /* Short, slowing roll in the direction of the throw. No stored particles
     * or collision updates; each fragment moves only four to eight units. */
    const int travel = (4 + (int)fragment) * age * (1500 - age) / (750 * 750);
    return (building_clock_point_t){(int16_t)(landing.x - direction * ((int)fragment * 2 - 4 + travel)), (int16_t)(landing.y + 2 - (age < 180 ? ((int)fragment + age / 60) % 2 : 0))};
}

static inline void draw_bottle_smash(building_clock_surface_t* renderer, building_clock_point_t landing, const building_clock_platform_t* platform, int direction, uint32_t elapsed_ms) {
    if (elapsed_ms >= 750U)
        return;
    for (unsigned fragment = 0U; fragment < 5U; fragment++) {
        building_clock_point_t point = rolling_bottle_fragment(landing, direction, elapsed_ms, fragment);
        if (point.x < platform->x_start)
            point.x = platform->x_start;
        if (point.x > platform->x_end)
            point.x = platform->x_end;
        fill_rect(renderer, point.x, point.y, 1, 1, fragment == 2U ? COLOR_BOTTLE_LABEL : COLOR_BOTTLE);
    }
}

static inline void draw_bottle_throws(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    for (uint8_t id = 0U; id < scene->state.worker_count; id++) {
        const building_clock_bottle_throw_t* bottle = &scene->state.bottle_throws[id];
        if (bottle->direction == 0 || scene->state.elapsed_ms < bottle->elapsed_ms || scene->state.elapsed_ms - bottle->elapsed_ms >= BUILDING_CLOCK_BOTTLE_FLIGHT_MS + 750U)
            continue;
        const uint32_t age = (uint32_t)(scene->state.elapsed_ms - bottle->elapsed_ms);
        if (bottle->hit_kind != BUILDING_CLOCK_BALANCE_NONE && age >= bottle->hit_age_ms) {
            const int t = (int)(age - bottle->hit_age_ms);
            const int x = bottle->hit_position.x, y = bottle->hit_position.y;
            if (t < 120) {
                fill_rect(renderer, x - 4, y, 9, 1, COLOR_WORKER);
                fill_rect(renderer, x, y - 4, 1, 9, COLOR_LADDER);
                fill_rect(renderer, x - 2, y - 2, 1, 1, COLOR_WORKER);
                fill_rect(renderer, x + 2, y + 2, 1, 1, COLOR_WORKER);
            }
            if (t < 450) {
                for (int piece = 0; piece < 5; piece++) {
                    int px = x - bottle->direction * t * (20 + piece * 8) / 1000;
                    int py = y + piece % 2 + (t * t * 300 - t * (piece * 10000)) / 1000000;
                    for (uint8_t floor = 0U; floor < scene->world->platform_count; floor++) {
                        const building_clock_platform_t* platform = &scene->world->platforms[floor];
                        if (platform->surface_y >= y && py >= platform->surface_y - 1 && px >= platform->x_start && px <= platform->x_end)
                            py = platform->surface_y - 1;
                    }
                    fill_rect(renderer, px, py, 1, 1, piece == 2 ? COLOR_BOTTLE_LABEL : COLOR_BOTTLE);
                }
            }
            continue;
        }
        const bottle_landing_t landing = tossed_bottle_landing(scene->world, bottle->origin, bottle->direction);
        if (age < landing.elapsed_ms) {
            const building_clock_point_t point = tossed_bottle_position(bottle->origin, bottle->direction, age);
            draw_bottle(renderer, point.x, point.y, age / 100U, bottle->direction);
        } else if (landing.hit)
            draw_bottle_smash(renderer, landing.position, &scene->world->platforms[landing.platform_id], bottle->direction, age - landing.elapsed_ms);
    }
}

static inline void draw_mouse_whiskers(building_clock_surface_t* renderer, int x, int y, int facing, unsigned style) {
    if (style >= 4U) {
        static const building_clock_draw_color_t colors[] = {{237, 229, 205, 255}, {184, 188, 201, 255}, {129, 117, 156, 255}};
        set_color(renderer, style == 10U ? COLOR_MOUSE_WHISKERS : colors[style >= 7U ? style - 7U : style - 4U]);
        if (style >= 7U) {
            (void)building_clock_draw_line(renderer, x + facing * 2, y - 1, x + facing * (style == 10U ? 4 : 3), y - 2);
            return;
        }
        for (int whisker = -1; whisker <= 1; whisker++) {
            (void)building_clock_draw_line(renderer, x - 1, y - 1 + whisker, x - 5, y - 1 + whisker * 2);
            (void)building_clock_draw_line(renderer, x + 3, y - 1 + whisker, x + 7, y - 1 + whisker * 2);
        }
        return;
    }
    set_color(renderer, style == 3U ? (building_clock_draw_color_t){193, 184, 190, 255} : COLOR_WORKER);
    if (style == 0U) {
        (void)building_clock_draw_line(renderer, x + facing * 2, y - 1, x + facing * 4, y - 2);
        return;
    }
    const int length = style == 3U ? 3 : 5;
    (void)building_clock_draw_line(renderer, x - 1, y - 1, x - length, y - 2);
    (void)building_clock_draw_line(renderer, x + 2, y - 1, x + length + 1, y - 2);
    if (style == 2U) {
        (void)building_clock_draw_line(renderer, x + facing * 2, y, x + facing * 5, y + 1);
    } else if (style == 3U) {
        (void)building_clock_draw_line(renderer, x - 1, y + 1, x - length, y + 1);
        (void)building_clock_draw_line(renderer, x + 2, y + 1, x + length + 1, y + 1);
    }
}

static inline void draw_mouse_whisker_variant(building_clock_surface_t* renderer, const building_clock_animal_story_t* story, unsigned whiskers) {
    const building_clock_animal_t* a = &story->mouse;
    if (!a->visible)
        return;
    const building_clock_point_t jump = building_clock_animal_jump_offset(a);
    const bool airborne = a->jump_elapsed_ms != 0U;
    const int d = a->facing, x = a->position.x + jump.x, y = a->position.y + jump.y;
    const int size = story->mouse_enlarged ? 2 : 1;
    const unsigned gait = (a->gait_units / 2U) % 4U;
    const bool moving = airborne || a->pose == BUILDING_CLOCK_ANIMAL_WALK || a->pose == BUILDING_CLOCK_ANIMAL_RUN || a->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP;
    const bool flashing = story->phase == BUILDING_CLOCK_ANIMALS_TRANSFORM && story->phase_elapsed_ms < 1800U;
    const building_clock_draw_color_t fur =
        flashing ? (story->phase_elapsed_ms / 100U) % 2U == 0U ? (building_clock_draw_color_t){252, 236, 203, 255} : (building_clock_draw_color_t){226, 131, 173, 255} : COLOR_MOUSE_FUR;
    const building_clock_draw_color_t pink = COLOR_MOUSE_PAWS;
    if (a->pose == BUILDING_CLOCK_ANIMAL_PEEK) {
        fill_rect(renderer, x - 3, y - 3, 6, 3, fur);
        fill_rect(renderer, x - 2, y - 5, 2, 2, pink);
        fill_rect(renderer, x + 2, y - 3, 1, 1, COLOR_WORKER);
        return;
    }
    if (a->pose == BUILDING_CLOCK_ANIMAL_CLIMB && !airborne) {
        fill_rect(renderer, x - size, y - 7 * size, 2 * size + 1, 6 * size, fur);
        const int hy = a->climb_direction < 0 ? y - 8 * size : y - 3 * size;
        fill_rect(renderer, x - 2, hy - 1, 5, 4, fur);
        fill_rect(renderer, x - 3, hy - 3, 2, 3, pink);
        fill_rect(renderer, x + d * 2, hy, 1, 1, COLOR_BACKGROUND);
        fill_rect(renderer, x - 4, y - 5 - (gait < 2U ? 3 : 0), 2, 1, pink);
        fill_rect(renderer, x + 3, y - 5 - (gait < 2U ? 0 : 3), 2, 1, pink);
        set_color(renderer, pink);
        const int tail_y = a->climb_direction < 0 ? y : y - 8 * size;
        const int tail_direction = a->climb_direction < 0 ? -1 : 1;
        (void)building_clock_draw_line(renderer, x + 2, tail_y + tail_direction, x + 6, tail_y + tail_direction * 3);
        (void)building_clock_draw_line(renderer, x + 6, tail_y + tail_direction * 3, x + 7, tail_y + tail_direction * 6);
        return;
    }
    const int bob = moving && gait == 1U ? -1 : 0;
    const bool skidding = a->pose == BUILDING_CLOCK_ANIMAL_SKID && !airborne;
    const unsigned skid_ms = a->pose_elapsed_ms < 150U ? a->pose_elapsed_ms : 150U;
    const int counterbalance = skidding ? work_triangle(skid_ms, 150U, 8 * size) : 0;
    const int head_x = x - d * counterbalance / 4;
    const int width = 6 + size * 2, height = 3 + size * 2;
    fill_rect(renderer, x - width / 2, y - height - 1 + bob, width, height, fur);
    fill_rect(renderer, x - width / 2 + 1, y - height - 2 + bob, width - 2, 2, fur);
    const int eating = a->pose == BUILDING_CLOCK_ANIMAL_EAT ? (int)(a->pose_elapsed_ms / 120U % 2U) + 2 : 0;
    const int sniff = a->pose == BUILDING_CLOCK_ANIMAL_SNIFF ? (int)(a->pose_elapsed_ms / 160U % 2U) : 0;
    const int nose_x = head_x + d * (width / 2 + 2), nose_y = y - height + 1 + bob + eating + sniff;
    fill_rect(renderer, head_x + d * (width / 2 - 2) - 1, nose_y - 2, 4, 4, fur);
    fill_rect(renderer, head_x + d * 2 - 1, nose_y - 4 - size, 2 + size, 3 + size, fur);
    fill_rect(renderer, head_x + d * 2, nose_y - 3 - size, 1 + size, 2, pink);
    fill_rect(renderer, head_x - d, nose_y - 3, 2, 2, pink);
    fill_rect(renderer, nose_x, nose_y, 2, 1, pink);
    fill_rect(renderer, nose_x - d * 2, nose_y - 2, 1, 1, COLOR_BACKGROUND);
    if (story->mouse_enlarged) {
        fill_rect(renderer, x - 2, y - 4, 5, 2, COLOR_WORKER);
        fill_rect(renderer, nose_x - d * 3, nose_y - 4, 3, 1, COLOR_BOOTS);
        fill_rect(renderer, nose_x, nose_y + 1, 2, 2, COLOR_WORKER);
    }
    draw_mouse_whiskers(renderer, nose_x, nose_y, d, whiskers);
    if (whiskers >= 4U && whiskers < 7U)
        fill_rect(renderer, nose_x - (d < 0 ? 1 : 0), nose_y - 1, 3, 2, pink);
    set_color(renderer, pink);
    const int tail = x - d * (width / 2 + 6 + size);
    (void)building_clock_draw_line(renderer, x - d * width / 2, y - 2 + bob, tail, y - 1 - (int)(gait % 2U) - counterbalance);
    (void)building_clock_draw_line(renderer, tail, y - 1 - (int)(gait % 2U) - counterbalance, tail - d * 2, y - 3 - counterbalance);
    const int stride = airborne ? -1 : moving ? (int)gait - 1 : 0;
    fill_rect(renderer, x - 3 - stride - (d < 0 ? counterbalance / 2 : 0), y - 1, 3, 1, pink);
    fill_rect(renderer, x + 2 + stride + (d > 0 ? counterbalance / 2 : 0), y - 1, 3, 1, pink);
    if (a->pose == BUILDING_CLOCK_ANIMAL_ROAR) {
        const int paw_y = y - 7 - (int)(a->pose_elapsed_ms / 220U % 2U);
        fill_rect(renderer, x + d * 6, paw_y, 2, 3, pink);
        fill_rect(renderer, x + d * 7, paw_y - 2, 3, 1, fur);
    }
    if (flashing) {
        const int pulse = (int)(story->phase_elapsed_ms / 100U % 3U);
        fill_rect(renderer, x - 12 - pulse, y - 9, 3, 1, COLOR_WORKER_ACTION);
        fill_rect(renderer, x + 11 + pulse, y - 8, 3, 1, COLOR_WORKER_ACTION);
        fill_rect(renderer, x - 1, y - 17 - pulse, 1, 3, COLOR_WORKER_ACTION);
    }
    if (a->pose == BUILDING_CLOCK_ANIMAL_SKID && a->pose_elapsed_ms < 150U) {
        fill_rect(renderer, x - d * 6, y - 1, 2, 1, COLOR_BOOTS);
        fill_rect(renderer, x - d * 9, y - 2, 1, 1, COLOR_ROPE);
    }
}

static inline void draw_mouse(building_clock_surface_t* renderer, const building_clock_animal_story_t* story) {
    draw_mouse_whisker_variant(renderer, story, 10U);
}

/* Cat-local rectangles mirror about the feet, including their full width. */
static inline void cat_patch(building_clock_surface_t* renderer, int x, int y, int facing, int left, int top, int width, int height, building_clock_draw_color_t color) {
    fill_rect(renderer, x + (facing > 0 ? left : -left - width + 1), y + top, width, height, color);
}

/* Face alternatives are previewed by the host contact-sheet test. Eleven is
 * the selected C4-D face; zero retains the original for comparison. */
static inline void draw_cat_face_variant(building_clock_surface_t* renderer, const building_clock_animal_story_t* story, unsigned face) {
    const building_clock_animal_t* a = &story->cat;
    if (!a->visible)
        return;
    const building_clock_draw_color_t fur = {160, 157, 183, 255}, stripes = {90, 73, 116, 255};
    const building_clock_draw_color_t cream = {231, 224, 199, 255}, pink = {211, 139, 158, 255}, eyes = {166, 222, 91, 255};
    const building_clock_point_t jump = building_clock_animal_jump_offset(a);
    const bool airborne = a->jump_elapsed_ms != 0U;
    const int x = a->position.x + jump.x, y = a->position.y + jump.y, d = a->facing;
    const unsigned frame = a->gait_units / 3U % 4U;
    const bool frightened = story->phase >= BUILDING_CLOCK_ANIMALS_STARTLED;
    const bool searching = story->phase == BUILDING_CLOCK_ANIMALS_SEARCH;
    const bool moving = airborne || a->pose == BUILDING_CLOCK_ANIMAL_WALK || a->pose == BUILDING_CLOCK_ANIMAL_RUN || a->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP;
    /* M11 D: freeze the raised front paw for the end of the EXISTING alert,
     * then resume the real chase. Do not extend the animal's pause/route. */
    const bool paw_freeze = story->phase == BUILDING_CLOCK_ANIMALS_ALERT && story->phase_elapsed_ms >= 600U;
    const bool hunting = !frightened && (story->phase >= BUILDING_CLOCK_ANIMALS_CHASE_MOUSE || paw_freeze);
    const bool sitting = !moving && !hunting && !frightened && a->pose == BUILDING_CLOCK_ANIMAL_ALERT;
    if (a->pose == BUILDING_CLOCK_ANIMAL_PEEK) {
        fill_rect(renderer, x - 3, y - 4, 7, 4, fur);
        fill_rect(renderer, x - 3, y - 7, 2, 3, fur);
        fill_rect(renderer, x + 2, y - 7, 2, 3, fur);
        cat_patch(renderer, x, y, d, 0, -3, 3, 1, eyes);
        cat_patch(renderer, x, y, d, 1, -3, 1, 1, COLOR_BACKGROUND);
        return;
    }
    if (a->pose == BUILDING_CLOCK_ANIMAL_CLIMB && !airborne) {
        fill_rect(renderer, x - 2, y - 13, 5, 10, fur);
        fill_rect(renderer, x - 1, y - 11, 3, 2, stripes);
        const int hy = a->climb_direction < 0 ? y - 15 : y - 6;
        fill_rect(renderer, x - 3, hy, 7, 5, fur);
        fill_rect(renderer, x - 3, hy - 3, 2, 3, fur);
        fill_rect(renderer, x + 2, hy - 3, 2, 3, fur);
        cat_patch(renderer, x, hy, d, 0, 1, 3, 2, eyes);
        cat_patch(renderer, x, hy, d, 1, 1, 1, 2, COLOR_BACKGROUND);
        fill_rect(renderer, x + d * 4, hy + 3, 1, 1, pink);
        fill_rect(renderer, x - 5, y - 10 - (frame < 2U ? 3 : 0), 3, 2, fur);
        fill_rect(renderer, x + 3, y - 10 - (frame < 2U ? 0 : 3), 3, 2, fur);
        fill_rect(renderer, x - 4, y - 3 - (frame < 2U ? 2 : 0), 2, 2, fur);
        fill_rect(renderer, x + 3, y - 3 - (frame < 2U ? 0 : 2), 2, 2, fur);
        const int tail_y = a->climb_direction < 0 ? y : y - 16;
        const int tail_direction = a->climb_direction < 0 ? -1 : 1;
        draw_limb(renderer, x + 2, tail_y + tail_direction * 4, x + 7, tail_y + tail_direction * 7, stripes);
        draw_limb(renderer, x + 7, tail_y + tail_direction * 7, x + 7, tail_y + tail_direction * 11, fur);
        fill_rect(renderer, x + 5, tail_y + tail_direction * 12 - (tail_direction > 0 ? 1 : 0), 3, 2, fur);
        return;
    }
    const int bob = moving && frame == 1U ? -1 : 0;
    /* A shallow, long back and tucked belly keep the adult silhouette lean. */
    if (sitting) {
        cat_patch(renderer, x, y, d, -5, -11, 7, 10, fur);
        cat_patch(renderer, x, y, d, -6, -6, 5, 5, fur);
        cat_patch(renderer, x, y, d, -5, -10, 3, 2, stripes);
        cat_patch(renderer, x, y, d, 1, -7, 2, 6, cream);
        cat_patch(renderer, x, y, d, -6, -1, 10, 1, cream);
    } else {
        cat_patch(renderer, x, y, d, -8, -8 + bob, 14, 4, fur);
        cat_patch(renderer, x, y, d, -7, -9 + bob, 5, 2, fur);
        cat_patch(renderer, x, y, d, 3, -9 + bob, 4, 4, fur);
        cat_patch(renderer, x, y, d, -2, -5 + bob, 6, 1, cream);
        cat_patch(renderer, x, y, d, -5, -9 + bob, 2, 3, stripes);
        cat_patch(renderer, x, y, d, -1, -8 + bob, 2, 3, stripes);
        cat_patch(renderer, x, y, d, 3, -9 + bob, 1, 3, stripes);
        const int stride = airborne ? -1 : moving ? (int)frame - 1 : 0;
        const int lift = frightened && moving ? (frame < 2U ? 2 : 0) : 0;
        cat_patch(renderer, x, y, d, -6 - stride, -4, 2, 4 - lift, stripes);
        cat_patch(renderer, x, y, d, 4 + stride, -5, 2, paw_freeze ? 3 : 5 - (frightened ? 2 - lift : 0), fur);
        cat_patch(renderer, x, y, d, -7 - stride, -1 - lift, 3, 1, cream);
        cat_patch(renderer, x, y, d, 4 + stride, paw_freeze ? -3 : -1 - (frightened ? 2 - lift : 0), 3, 1, cream);
    }
    const bool look_back = frightened && (a->pose_elapsed_ms / 200U) % 3U == 0U;
    const int gaze = look_back ? -d : d;
    const int hx = x + d * (look_back ? 3 : sitting ? 3 : 8);
    const int hy = y - (sitting ? 13 : searching ? 7 : frightened ? 11 : hunting ? 7 : 9) + bob + (a->pose == BUILDING_CLOCK_ANIMAL_SNIFF ? (int)(a->pose_elapsed_ms / 180U % 2U) : 0);
    cat_patch(renderer, hx, hy, gaze, -2, -2, 6, 5, fur);
    if (face == 0U) {
        cat_patch(renderer, hx, hy, gaze, 1, 1, 4, 2, cream);
    } else if (face == 1U) {
        cat_patch(renderer, hx, hy, gaze, 1, 1, 2, 1, cream);
    } else if (face == 3U) {
        cat_patch(renderer, hx, hy, gaze, -1, 1, 2, 2, cream);
        cat_patch(renderer, hx, hy, gaze, 2, 1, 1, 1, cream);
    }
    if (face >= 4U) {
        /* Later eye studies all retain C4's head and ears. */
        const unsigned style = face >= 8U ? 3U : face - 4U;
        cat_patch(renderer, hx, hy, gaze, -3, -3, 7, 6, fur);
        if (frightened) {
            cat_patch(renderer, hx, hy, gaze, -5, -3, 3, 2, stripes);
            cat_patch(renderer, hx, hy, gaze, 3, -3, 3, 2, stripes);
        } else if (hunting && a->pose != BUILDING_CLOCK_ANIMAL_ALERT) {
            cat_patch(renderer, hx, hy, gaze, -5, -5, 2, 2, fur);
            cat_patch(renderer, hx, hy, gaze, -4, -4, 5, 2, fur);
            cat_patch(renderer, hx, hy, gaze, -4, -4, 2, 1, pink);
            if (style == 1U || style == 3U)
                cat_patch(renderer, hx, hy, gaze, -6, -4, 2, 1, fur);
        } else {
            const int height = style == 0U || style == 3U ? 5 : 4;
            const int width = style == 1U || style == 2U ? 4 : 3;
            /* Stepped triangular ears: narrow tips, broad pink-lined bases. */
            cat_patch(renderer, hx, hy, gaze, -3, -2 - height, 1, height, fur);
            cat_patch(renderer, hx, hy, gaze, -2, -1 - height, 1, height - 1, fur);
            cat_patch(renderer, hx, hy, gaze, -3, -height, width, height - 2, fur);
            cat_patch(renderer, hx, hy, gaze, -2, -height, 1, height - 3, pink);
            cat_patch(renderer, hx, hy, gaze, 3, -1 - height, 1, height - 1, fur);
            cat_patch(renderer, hx, hy, gaze, 2, -height, 2, height - 2, fur);
            cat_patch(renderer, hx, hy, gaze, 4 - width, 1 - height, width, height - 2, fur);
            cat_patch(renderer, hx, hy, gaze, 2, 1 - height, 1, height - 3, pink);
        }
        if (face >= 8U) {
            const unsigned study = face - 8U;
            const bool round = study == 0U || study == 2U || (study == 3U && frightened);
            const int width = study == 0U ? 5 : 6;
            const int height = study == 0U ? 4 : study == 2U ? 6 : study == 3U && !frightened ? 4 : 5;
            const int top = height > 4 ? -4 : -3;
            /* Rounded outlines are stepped pixels, with no filtered edges. */
            for (int row = 0; row < height; row++) {
                const bool end = row == 0 || row == height - 1;
                const int inset = end && (round || study == 3U) ? 1 : 0;
                cat_patch(renderer, hx, hy, gaze, -1 + inset, top + row, width - inset * 2, 1, eyes);
            }
            const int pupil = study == 3U ? 2 : 1;
            cat_patch(renderer, hx, hy, gaze, pupil, top + (round ? 1 : 0), 1, height - (round ? 2 : 0), COLOR_BACKGROUND);
            cat_patch(renderer, hx, hy, gaze, 0, top + (round ? 1 : 0), 1, 1, cream);
            if (study == 3U && hunting) {
                cat_patch(renderer, hx, hy, gaze, -1, top, 3, 1, stripes);
                cat_patch(renderer, hx, hy, gaze, -1, top + 1, 1, 1, stripes);
            }
        } else if (style == 2U) {
            cat_patch(renderer, hx, hy, gaze, -3, -2, 2, 3, eyes);
            cat_patch(renderer, hx, hy, gaze, -2, -2, 1, 3, COLOR_BACKGROUND);
            cat_patch(renderer, hx, hy, gaze, 1, -2, 3, 3, eyes);
            cat_patch(renderer, hx, hy, gaze, 2, -2, 1, 3, COLOR_BACKGROUND);
        } else {
            const int width = style == 0U ? 4 : 5;
            const int height = style == 3U || frightened ? 4 : 3;
            cat_patch(renderer, hx, hy, gaze, -1, -3, width, height, eyes);
            cat_patch(renderer, hx, hy, gaze, 1, -3, 1, height, COLOR_BACKGROUND);
            if (style == 3U)
                cat_patch(renderer, hx, hy, gaze, 0, -3, 1, 1, cream);
        }
        if (hunting) {
            cat_patch(renderer, hx, hy, gaze, -3, -3, 2, 1, stripes);
            cat_patch(renderer, hx, hy, gaze, -1, -3, 2, 1, stripes);
            if (style == 1U) {
                cat_patch(renderer, hx, hy, gaze, -1, -2, 1, 1, stripes);
                cat_patch(renderer, hx, hy, gaze, 3, -3, 1, 1, stripes);
            }
        }
    } else if (frightened) {
        /* Flat ears, bulging eyes and an anxious backward glance. */
        cat_patch(renderer, hx, hy, gaze, -4, -3, 3, 2, stripes);
        cat_patch(renderer, hx, hy, gaze, 3, -3, 3, 2, stripes);
        cat_patch(renderer, hx, hy, gaze, 0, -3, 4, 4, cream);
        cat_patch(renderer, hx, hy, gaze, 1, -2, 3, 3, eyes);
        cat_patch(renderer, hx, hy, gaze, 2, -2, 1, 3, COLOR_BACKGROUND);
    } else {
        if (hunting && a->pose != BUILDING_CLOCK_ANIMAL_ALERT) {
            cat_patch(renderer, hx, hy, gaze, -4, -4, 2, 2, fur);
            cat_patch(renderer, hx, hy, gaze, -3, -3, 5, 2, fur);
            cat_patch(renderer, hx, hy, gaze, -3, -3, 2, 1, pink);
        } else {
            /* Upright at rest; the leading ear tips toward a noticed mouse. */
            cat_patch(renderer, hx, hy, gaze, -2, -5, 2, 3, fur);
            cat_patch(renderer, hx, hy, gaze, a->pose == BUILDING_CLOCK_ANIMAL_ALERT ? 3 : 2, -4, 2, 3, fur);
            cat_patch(renderer, hx, hy, gaze, -1, -4, 1, 2, pink);
        }
        cat_patch(renderer, hx, hy, gaze, 0, -1, 4, 2, eyes);
        cat_patch(renderer, hx, hy, gaze, 2, -1, 1, 2, COLOR_BACKGROUND);
        if (hunting) {
            cat_patch(renderer, hx, hy, gaze, -1, -2, 2, 1, stripes);
            cat_patch(renderer, hx, hy, gaze, 1, -1, 1, 1, stripes);
        }
    }
    fill_rect(renderer, hx + gaze * (face == 0U ? 5 : 3), hy + 1, 1, 1, pink);
    set_color(renderer, face == 2U || face >= 4U ? fur : cream);
    if (face == 0U) {
        (void)building_clock_draw_line(renderer, hx + gaze * 3, hy + 1, hx + gaze * 6, hy);
        (void)building_clock_draw_line(renderer, hx + gaze * 3, hy + 2, hx + gaze * 6, hy + 3);
    } else {
        /* Separate short whiskers, not a cream wedge projecting like a beak. */
        (void)building_clock_draw_line(renderer, hx - gaze * 2, hy + 1, hx - gaze * 4, hy);
        (void)building_clock_draw_line(renderer, hx - gaze * 2, hy + 2, hx - gaze * 4, hy + 3);
        if (face != 2U && face < 4U)
            fill_rect(renderer, hx + gaze * 4, hy + 2, 1, 1, cream);
    }
    const int tx = x - d * 7;
    if (frightened) {
        draw_limb(renderer, tx, y - 6 + bob, tx - d * 3, y - 12, stripes);
        draw_limb(renderer, tx - d * 3, y - 12, tx - d * 6, y - 10 - (int)frame, fur);
        fill_rect(renderer, tx - d * 6, y - 11 - (int)frame, 2, 2, cream);
    } else if (moving && !searching) {
        draw_limb(renderer, tx, y - 6 + bob, tx - d * 5, y - 9 + (int)frame, stripes);
        draw_limb(renderer, tx - d * 5, y - 9 + (int)frame, tx - d * 8, y - 7, fur);
    } else {
        /* A clear upright C-shaped tail is part of the feline silhouette. */
        const int sway = (int)(a->pose_elapsed_ms / 220U % 3U) - 1;
        draw_limb(renderer, tx, y - 6, tx - d * 4, y - 11, stripes);
        draw_limb(renderer, tx - d * 4, y - 11, tx - d * 4 + sway, y - 16, fur);
        draw_limb(renderer, tx - d * 4 + sway, y - 16, tx - d + sway, y - 18, fur);
        draw_limb(renderer, tx - d + sway, y - 18, tx + d + sway, y - 16, fur);
        fill_rect(renderer, tx + sway, y - 15, 2, 2, stripes);
    }
    if (frightened && a->pose_elapsed_ms / 150U % 3U == 0U) {
        fill_rect(renderer, hx - gaze * 4, hy - 7, 1, 2, COLOR_DEBUG);
        fill_rect(renderer, hx - gaze * 5, hy - 5, 1, 1, COLOR_DEBUG);
    }
    if (a->pose == BUILDING_CLOCK_ANIMAL_SKID && a->pose_elapsed_ms < 150U) {
        fill_rect(renderer, x - d * 8, y - 1, 2, 1, COLOR_ROPE);
        fill_rect(renderer, x - d * 11, y - 2, 1, 1, COLOR_BOOTS);
    }
}

static inline void draw_cat(building_clock_surface_t* renderer, const building_clock_animal_story_t* story) {
    draw_cat_face_variant(renderer, story, 11U);
}

static inline void draw_animals(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    const building_clock_animal_story_t* s = &scene->state.animals;
    if (s->phase == BUILDING_CLOCK_ANIMALS_DORMANT)
        return;
    if (s->cheese_present) {
        int x = s->cheese_position.x, y = s->cheese_position.y;
        if (s->phase == BUILDING_CLOCK_ANIMALS_DROP) {
            const int t = (int)s->phase_elapsed_ms;
            x = s->drop_origin.x + (x - s->drop_origin.x) * t / 600;
            y = s->drop_origin.y + (y - s->drop_origin.y) * t * t / (600 * 600);
        }
        const int bites = s->phase == BUILDING_CLOCK_ANIMALS_EAT ? s->phase_elapsed_ms > 800U ? 2 : s->phase_elapsed_ms > 400U ? 1 : 0 : 0;
        fill_rect(renderer, x - 3 + bites, y - 3, 7 - bites * 2, 3, COLOR_LADDER);
        if (bites < 2) {
            fill_rect(renderer, x - 1, y - 5, 4 - bites, 2, COLOR_WORKER_ACTION);
            fill_rect(renderer, x, y - 2, 1, 1, COLOR_BOOTS);
            fill_rect(renderer, x + 2, y - 4, 1, 1, COLOR_ROPE);
        }
    }
    draw_cat(renderer, s);
    draw_mouse(renderer, s);
}

static inline void draw_break_props(building_clock_surface_t* renderer, const building_clock_worker_t* worker, int x, int y, int direction, break_pose_t pose, unsigned study) {
    const uint32_t ms = break_elapsed_ms(worker);
    if (worker->state == BUILDING_CLOCK_WORKER_SMOKE) {
        const bool inhaling = (ms >= 650U && ms < 1050U) || (ms >= 2400U && ms < 2800U);
        const int hand_x = x + direction * pose.hand_x, hand_y = y + pose.hand_y;
        fill_rect(renderer, hand_x + (direction > 0 ? 1 : -5), hand_y - 1, 5, 2, COLOR_WORKER);
        fill_rect(renderer, hand_x + (direction > 0 ? 6 : -7), hand_y - 1, 2, 2, (building_clock_draw_color_t){inhaling ? 255 : 188, 49, 42, 255});
        /* Two exhalations, each breaking into three distinct, fading puffs. */
        for (uint32_t puff = 0U; puff < 6U; puff++) {
            const uint32_t released = (puff < 3U ? 1050U : 2800U) + (puff % 3U) * 150U;
            if (ms < released || ms - released >= 900U)
                continue;
            const int age = (int)(ms - released);
            const int px = x + direction * (7 + age / 140) + (int)(puff % 2U);
            const int py = y - 13 - age / 65;
            const int size = 2 + age / 300;
            const building_clock_draw_color_t smoke = age < 300   ? (building_clock_draw_color_t){205, 208, 220, 255}
                                                      : age < 600 ? (building_clock_draw_color_t){129, 139, 166, 255}
                                                                  : (building_clock_draw_color_t){58, 65, 88, 255};
            fill_rect(renderer, px, py, size, 1, smoke);
            fill_rect(renderer, px + 1, py - 1, size - 1, 3, smoke);
            if (age > 450)
                fill_rect(renderer, px + size + 1, py - 2, 1, 1, smoke);
        }
    } else if (ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS) {
        const bool pouring = ms >= 500U && ms < 1400U;
        const building_clock_point_t bottle = worker->throw_forward ? forward_bottle_position(ms, study) : held_bottle_position(ms);
        draw_bottle(renderer, x + direction * bottle.x, y + bottle.y, pouring ? 3U : 0U, direction);
        if (pouring) {
            /* Four separate drops advance from the neck into the mouth.
             * There is no static stream or single blinking chin pixel. */
            for (unsigned drop = 0U; drop < 4U; drop++) {
                const building_clock_point_t pixel = pouring_drop_position(ms - 500U, drop, direction);
                fill_rect(renderer, x + pixel.x, y + pixel.y, 1, 1, COLOR_DRINK);
            }
        }
    }
}

/* Design zero is the unchanged game worker; others are contact-sheet studies. */
static inline void draw_worker_debris(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, const building_clock_worker_t* worker, const building_clock_job_t* job, int x,
                                      int y, int direction) {
    if (worker->carried_debris_id >= BUILDING_CLOCK_MAX_DEBRIS_PIECES)
        return;
    int sx = x + direction * 7, sy = y - 6;
    if (job != NULL && job->kind == BUILDING_CLOCK_JOB_CLEAR_DEBRIS && worker->state == BUILDING_CLOCK_WORKER_FINISH_JOB) {
        const building_clock_debris_t* debris = &scene->state.debris[worker->carried_debris_id];
        if (debris->debris_bay_id >= scene->world->debris_bay_count || job->action_duration_ms == 0U)
            return;
        const building_clock_rect_t bay = scene->world->debris_bays[debris->debris_bay_id].area;
        const unsigned progress = (unsigned)((uint64_t)worker->state_elapsed_ms * 1000U / job->action_duration_ms);
        const building_clock_point_t target = {(int16_t)(bay.x + (int)bay.width / 2), (int16_t)(bay.y + 8)};
        const building_clock_point_t position = sling_drop_position((building_clock_point_t){(int16_t)x, (int16_t)y}, direction, target, progress);
        draw_sling_sack(renderer, position.x, position.y);
        return;
    }
    draw_recovery_sack(renderer, sx, sy);
}

static inline void draw_balance_pose(building_clock_surface_t* renderer, const building_clock_worker_t* worker, uint64_t now, int x, int y, building_clock_draw_color_t uniform,
                                     building_clock_draw_color_t helmet, building_clock_draw_color_t skin, unsigned design, unsigned study) {
    static const int8_t sway[8] = {0, 1, 2, 1, -1, -2, -1, 0};
    static const uint8_t tempos[8] = {130, 100, 170, 140, 110, 150, 90, 120};
    const uint32_t age = now >= worker->balance.started_ms ? (uint32_t)(now - worker->balance.started_ms) : 0U;
    const uint32_t remaining = worker->balance.duration_ms > age ? worker->balance.duration_ms - age : 0U;
    const unsigned frame = age / tempos[study % 8U] % 8U;
    int strength = age < 250U ? (int)age * 1000 / 250 : remaining < 400U ? (int)remaining * 1000 / 400 : 1000;
    const bool gripping = worker->rope.phase != BUILDING_CLOCK_ROPE_NONE || worker->state == BUILDING_CLOCK_WORKER_CLIMB;
    const int lean = gripping ? 0 : sway[frame] * (study == 1U || study == 4U || study == 7U ? 2 : 1) * strength * worker->balance.direction / 1000;
    const int crouch = study == 3U || study == 5U ? (frame < 4U ? 2 : 1) : 0;
    const int body_x = x + lean, head_x = x + lean * 2;
    fill_rect(renderer, body_x - 3, y - 10 + crouch, 7, 6, uniform);
    fill_rect(renderer, head_x - 2, y - 14 + crouch, 5, 5, skin);
    fill_rect(renderer, head_x - 3, y - 18 + crouch, 7, 4, helmet);
    fill_rect(renderer, head_x - (design == 3U ? 3 : 5), y - 15 + crouch, design == 3U ? 9 : 11, 1, helmet);
    fill_rect(renderer, head_x + (worker->facing == BUILDING_CLOCK_FACING_LEFT ? -2 : 2), y - 13 + crouch, 1, 1, COLOR_BACKGROUND);
    const int spread = study == 2U || study == 6U ? 7 : 5;
    const int left_y = y - 12 + (frame < 4U ? -2 : 3), right_y = y - 12 + (frame < 4U ? 3 : -2);
    draw_limb(renderer, body_x - 2, y - 9 + crouch, body_x - 4, y - 11, uniform);
    draw_limb(renderer, body_x - 4, y - 11, body_x - spread, left_y, skin);
    draw_limb(renderer, body_x + 2, y - 9 + crouch, body_x + 4, y - 11, uniform);
    if (gripping)
        draw_limb(renderer, body_x + 4, y - 11, x, y - 16, skin);
    else if (worker->balance.cause == BUILDING_CLOCK_BALANCE_BOTTLE_HEAD && age < 650U)
        draw_limb(renderer, body_x + 4, y - 11, head_x + 4, y - 16 + crouch, skin);
    else
        draw_limb(renderer, body_x + 4, y - 11, body_x + spread, right_y, skin);
    const int lifted = study == 4U || study == 7U ? (frame < 4U ? 2 : 0) : 0;
    draw_limb(renderer, body_x - 1, y - 4 + crouch, x - 3, y - lifted, uniform);
    draw_limb(renderer, body_x + 1, y - 4 + crouch, x + 4, y, uniform);
    fill_rect(renderer, x - 4, y - lifted, 4, 2, COLOR_BOOTS);
    fill_rect(renderer, x + 3, y, 4, 2, COLOR_BOOTS);
}

/* One style per incident, using already-recorded deterministic data rather
 * than another random draw or persistent presentation field. */
static inline unsigned retaliation_attack_study(const building_clock_retaliation_t* r) {
    return ((r->repetitions ^ r->attacker_id ^ r->attacker_incarnation) & 1U) != 0U ? 8U : 10U;
}

/* Gesture tables use a 600 ms review cycle. Live rendering maps its existing
 * strike cadence onto that cycle without changing simulation timing. */
static inline unsigned retaliation_study_progress(unsigned study, uint32_t elapsed) {
    const uint32_t t = elapsed % 600U;
    const uint32_t hold = study == 9U || study == 11U ? 180U : 120U;
    if (t <= hold)
        return 0U;
    if (t < hold + 160U)
        return (unsigned)((t - hold) * 4U / 160U);
    if (t < hold + 220U)
        return 4U;
    return t < hold + 400U ? (unsigned)((hold + 400U - t) * 4U / 180U) : 0U;
}

static inline void draw_retaliation_study_arm(building_clock_surface_t* renderer, const building_clock_retaliation_t* r, int x, int y, int direction, building_clock_draw_color_t uniform,
                                              building_clock_draw_color_t skin, unsigned study) {
    /* Shoulder is (2, -11). Start with a vertical upper arm and a forearm
     * aimed down/forward. Lift both rounded, fixed-length limb segments;
     * turn the wrist so the blade continues pointing into the stomach. */
    static const int8_t upward[5][6] = {{2, -5, 5, -2, 3, -2}, {4, -5, 8, -3, 4, -2}, {5, -6, 9, -5, 4, -1}, {6, -7, 10, -7, 4, 0}, {7, -8, 11, -8, 4, 0}};
    static const int8_t forearm[5][2] = {{0, -6}, {2, -6}, {4, -4}, {6, -2}, {6, 0}};
    const bool drawing = r->phase == BUILDING_CLOCK_RETALIATION_ANGRY;
    const bool overhead = study == 10U || study == 11U;
    const unsigned progress = drawing || r->phase != BUILDING_CLOCK_RETALIATION_STRIKE ? 0U : retaliation_study_progress(study, r->phase_elapsed_ms);
    int ex, ey, hx, hy, blade_x, blade_y;
    if (overhead) {
        ex = 6;
        ey = -11;
        hx = ex + forearm[progress][0];
        hy = ey + forearm[progress][1];
        /* Exact quarter turn of the forearm vector: the knife is always
         * perpendicular, pointing forward at the top and down at contact. */
        blade_x = -forearm[progress][1] / 2;
        blade_y = forearm[progress][0] / 2;
    } else {
        ex = upward[progress][0];
        ey = upward[progress][1];
        hx = upward[progress][2];
        hy = upward[progress][3];
        blade_x = upward[progress][4];
        blade_y = upward[progress][5];
    }
    if (drawing) {
        const uint32_t t = r->phase_elapsed_ms;
        /* Bend across the jacket to an inner hip pocket, grip, withdraw,
         * then take up the appropriate low or overhead starting position. */
        fill_rect(renderer, x, y - 7, 2, 2, COLOR_BOOTS);
        const int lift = t < 300U ? 0 : t < 650U ? (int)(t - 300U) : 350;
        hx = -1 + (hx + 1) * lift / 350;
        hy = -6 + (hy + 6) * lift / 350;
        ex = 5 + (ex - 5) * lift / 350;
        ey = -7 + (ey + 7) * lift / 350;
        if (t < 150U) {
            hx = 5 - (int)t * 6 / 150;
            hy = -9 + (int)t * 3 / 150;
            ex = 4 + (int)t / 150;
            ey = -8 + (int)t / 150;
        }
        if (t < 220U)
            blade_x = blade_y = 0;
        else if (t < 400U) {
            blade_x = blade_x * (int)(t - 220U) / 180;
            blade_y = blade_y * (int)(t - 220U) / 180;
        }
    }
    draw_limb(renderer, x + direction * 2, y - 11, x + direction * ex, y + ey, uniform);
    draw_limb(renderer, x + direction * ex, y + ey, x + direction * hx, y + hy, skin);
    fill_rect(renderer, x + direction * hx, y + hy, 2, 2, skin);
    if (blade_x != 0 || blade_y != 0) {
        fill_rect(renderer, x + direction * hx, y + hy, 1, 2, COLOR_BOOTS);
        draw_limb(renderer, x + direction * hx, y + hy, x + direction * (hx + blade_x), y + hy + blade_y, (building_clock_draw_color_t){190, 203, 220, 255});
    }
    draw_limb(renderer, x - direction * 2, y - 10, x - direction * 5, y - 7, skin);
}

/* Elapsed time since the first hit, on the same review-time scale as the
 * arm poses. Successive bursts overlap; the steady trickle has its own clock.
 * Nothing is reset at a strike boundary or stored as a particle entity. */
static inline void draw_retaliation_bleeding(building_clock_surface_t* renderer, int x, int y, int direction, uint32_t elapsed) {
    const building_clock_draw_color_t red = {229, 36, 51, 255};
    const uint32_t latest_hit = elapsed / 600U;
    const unsigned intensity = latest_hit < 3U ? (unsigned)latest_hit : 3U;
    const int wound_size = 1 + (int)(intensity * 2U / 3U);
    fill_rect(renderer, x + direction * 3, y - 9, wound_size, wound_size, red);
    for (uint32_t previous = 0U; previous < 2U && previous <= latest_hit; previous++) {
        const int age = (int)(elapsed - (latest_hit - previous) * 600U);
        if (age >= 1100)
            continue;
        /* Use the intensity at birth, so an earlier burst never changes
         * size or gains droplets when a later strike lands. */
        const uint32_t hit = latest_hit - previous;
        const int count = hit < 3U ? 2 + (int)hit : 6;
        for (int drop = 0; drop < count; drop++) {
            const int dx = (drop % 2 == 0 ? -1 : 1) * (1 + age * (drop / 2 + 2) / 400);
            const int dy = -age * (drop % 3 + 3) / 200 + age * age / 40000;
            const int py = y - 8 + dy;
            fill_rect(renderer, x + direction * 4 + dx, py < y ? py : y, hit >= 3U && drop % 3 == 0 ? 2 : 1, 1, red);
        }
    }
    const uint32_t latest_drip = elapsed / 100U;
    for (uint32_t previous = 0U; previous < 5U && previous <= latest_drip; previous++) {
        const uint32_t birth = latest_drip - previous;
        const uint32_t birth_hit = birth / 6U;
        const uint32_t spacing = birth_hit == 0U ? 3U : birth_hit < 3U ? 2U : 1U;
        if (birth % spacing != 0U)
            continue;
        const int age = (int)(elapsed - birth * 100U);
        fill_rect(renderer, x + direction * 4 + (int)(birth % 3U) - 1, y - 7 + age * age / 30000, 1, birth_hit < 3U ? 1 : 2, red);
    }
    /* A bounded growing stain survives between bursts. */
    const int spread = (int)(latest_hit < 6U ? latest_hit : 6U);
    fill_rect(renderer, x - 3, y + 1, 1 + spread * 2, 1, red);
}

/* A short, accelerating buckle/topple, not a standing/prone sprite swap.
 * Coordinates are hip, shoulder and head centers, away from the attacker.
 * Interpolating these few key poses keeps the movement visible at 30 Hz. */
static inline void draw_retaliation_topple(building_clock_surface_t* renderer, int x, int y, int direction, uint32_t elapsed, building_clock_draw_color_t uniform, building_clock_draw_color_t helmet,
                                           building_clock_draw_color_t skin) {
    static const int8_t poses[6][6] = {{0, -5, 0, -10, 0, -14}, {-1, -5, 1, -10, 2, -14}, {-2, -4, 3, -9, 5, -12}, {-3, -3, 5, -7, 8, -9}, {-3, -3, 5, -5, 9, -6}, {-3, -3, 4, -3, 8, -3}};
    const unsigned frame = elapsed / 50U;
    const int fraction = (int)(elapsed % 50U);
    int p[6];
    for (unsigned coordinate = 0U; coordinate < 6U; coordinate++)
        p[coordinate] = poses[frame][coordinate] + (poses[frame + 1U][coordinate] - poses[frame][coordinate]) * fraction / 50;
    const int away = -direction;
    const int hip_x = x + away * p[0], hip_y = y + p[1];
    const int shoulder_x = x + away * p[2], shoulder_y = y + p[3];
    const int head_x = x + away * p[4], head_y = y + p[5];
    /* Buckled knees stay near the platform; arms fling outward as the torso
     * tips. Rotate the broad torso's thickness from sideways to vertical. */
    const int across = elapsed < 125U ? 1 : 0, down = elapsed < 125U ? 0 : 1;
    for (int offset = -1; offset <= 1; offset++)
        draw_limb(renderer, hip_x + offset * across, hip_y + offset * down, shoulder_x + offset * across, shoulder_y + offset * down, uniform);
    draw_limb(renderer, hip_x, hip_y, x + away * (elapsed < 150U ? 3 : -5), y, uniform);
    draw_limb(renderer, hip_x - away * 2, hip_y, x - away * 5, y, uniform);
    fill_rect(renderer, x - away * 5 - 1, y, 4, 2, COLOR_BOOTS);
    if (elapsed < 150U)
        fill_rect(renderer, x + away * 3 - 1, y, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, shoulder_x, shoulder_y, shoulder_x + away * 4, shoulder_y + (elapsed < 150U ? -3 : 1), skin);
    draw_limb(renderer, shoulder_x - away * 2, shoulder_y, hip_x - away * 3, hip_y + 1, skin);
    fill_rect(renderer, head_x - 2, head_y - 2, 5, 5, skin);
    fill_rect(renderer, head_x - 3, head_y - 4, 7, 2, helmet);
    fill_rect(renderer, head_x - 4, head_y - 2, 8, 1, helmet);
    fill_rect(renderer, head_x + direction, head_y, 1, 1, COLOR_BACKGROUND);
}

static inline bool draw_retaliation_pose(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, uint8_t id, int x, int y, building_clock_draw_color_t uniform,
                                         building_clock_draw_color_t helmet, building_clock_draw_color_t skin, unsigned study) {
    building_clock_retaliation_t pose = scene->state.retaliation;
    if (study == 0U) {
        study = retaliation_attack_study(&pose);
        if (pose.phase == BUILDING_CLOCK_RETALIATION_STRIKE)
            pose.phase_elapsed_ms = pose.phase_elapsed_ms * 600U / BUILDING_CLOCK_RETALIATION_STRIKE_MS;
    }
    const building_clock_retaliation_t* r = &pose;
    if (r->phase < BUILDING_CLOCK_RETALIATION_ANGRY || (id != r->attacker_id && id != r->thrower_id) || (id == r->attacker_id && r->phase == BUILDING_CLOCK_RETALIATION_APPROACH))
        return false;
    const bool attacker = id == r->attacker_id;
    const int direction = scene->state.workers[id].facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const bool jab = r->phase == BUILDING_CLOCK_RETALIATION_STRIKE && retaliation_study_progress(study, r->phase_elapsed_ms) >= 3U;
    const int recoil = !attacker && jab ? direction * -2 : 0;
    const building_clock_draw_color_t red = {229, 36, 51, 255};
    if (!attacker && r->phase == BUILDING_CLOCK_RETALIATION_FALL) {
        const uint32_t t = r->phase_elapsed_ms;
        /* The pool is fixed in world space. Clip each coarse body rectangle
         * against its surface as the body sinks, never against a moving pool. */
        fill_rect(renderer, x - 12, y + 1, 25, 2, red);
        if (t < 250U) {
            draw_retaliation_topple(renderer, x, y, direction, t, uniform, helmet, skin);
            return true;
        } else {
            const int sink = t > 350U ? (int)((t - 350U) * 9U / 450U) : 0;
            const building_clock_draw_rect_t pieces[4] = {
                {x - 5, y - 4 + sink, 10, 4}, {x - direction * 8 - 2, y - 5 + sink, 5, 4}, {x - direction * 8 - 3, y - 6 + sink, 6, 2}, {x + direction * 5, y - 3 + sink, 5, 3}};
            const building_clock_draw_color_t colors[4] = {uniform, skin, helmet, COLOR_BOOTS};
            for (unsigned piece = 0U; piece < 4U; piece++) {
                const building_clock_draw_rect_t p = pieces[piece];
                const int height = p.y + p.h > y + 1 ? y + 1 - p.y : p.h;
                if (height > 0)
                    fill_rect(renderer, p.x, p.y, p.w, height, colors[piece]);
            }
            return true;
        }
    }
    const int lean = attacker ? 0 : recoil;
    fill_rect(renderer, x - 3 + lean, y - 11, 7, 7, uniform);
    fill_rect(renderer, x - 2 + lean, y - 16, 5, 5, skin);
    const bool flat_cap = (id + scene->state.workers[id].incarnation) % 2U != 0U;
    fill_rect(renderer, x - 3 + lean, y - 19, flat_cap ? 5 : 7, flat_cap ? 2 : 3, helmet);
    fill_rect(renderer, x - 4 + lean, y - 17, 8, 2, helmet);
    fill_rect(renderer, x + lean + (flat_cap ? direction * 3 - 2 : -5), y - 16, flat_cap ? 5 : 11, 1, helmet);
    fill_rect(renderer, x + direction * 2 + lean, y - 14, 1, 1, COLOR_BACKGROUND);
    fill_rect(renderer, x + direction * 3 + lean, y - 13, 2, 2, skin);
    fill_rect(renderer, x + direction + lean, y - 12, 2, 1, COLOR_BACKGROUND);
    draw_limb(renderer, x - 1 + lean, y - 5, x - 3, y, uniform);
    draw_limb(renderer, x + 1 + lean, y - 5, x + 3, y, uniform);
    fill_rect(renderer, x - 4, y, 4, 2, COLOR_BOOTS);
    fill_rect(renderer, x + 2, y, 4, 2, COLOR_BOOTS);
    if (attacker) {
        draw_retaliation_study_arm(renderer, r, x + lean, y, direction, uniform, skin, study);
    } else {
        draw_limb(renderer, x - direction * 2, y - 10, x - direction * 5, y - (jab ? 15 : 12), skin);
        draw_limb(renderer, x + direction * 2, y - 10, x + direction * 5, y - 12, skin);
        if (r->phase == BUILDING_CLOCK_RETALIATION_STRIKE && r->phase_elapsed_ms >= 240U) {
            draw_retaliation_bleeding(renderer, x, y, direction, r->phase_elapsed_ms - 240U);
        }
    }
    return true;
}

#include "building_clock_climb_art.inc"
#include "building_clock_tea_art.inc"

static inline void draw_worker_study(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, uint8_t worker_id, bool show_id, unsigned design, unsigned study) {
    static const int stride[8] = {-3, -2, 0, 2, 3, 2, 0, -2};
    static const building_clock_draw_color_t uniforms[3] = {{92, 104, 191, 255}, {74, 143, 151, 255}, {139, 88, 136, 255}};
    static const building_clock_draw_color_t coats[5] = {{73, 106, 166, 255}, {118, 143, 118, 255}, {77, 84, 137, 255}, {111, 137, 127, 255}, {130, 100, 153, 255}};
    static const building_clock_draw_color_t hats[5] = {{230, 186, 91, 255}, {225, 221, 200, 255}, {178, 91, 92, 255}, {121, 170, 175, 255}, {139, 171, 197, 255}};
    static const building_clock_draw_color_t skins[5] = {{224, 167, 128, 255}, {224, 181, 146, 255}, {213, 153, 120, 255}, {220, 180, 153, 255}, {184, 128, 103, 255}};
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    if (worker->presence == BUILDING_CLOCK_WORKER_ABSENT)
        return;
    const building_clock_job_t* job = worker->current_job_id < BUILDING_CLOCK_MAX_JOBS ? &scene->state.jobs[worker->current_job_id] : NULL;
    const unsigned frame = worker_frame(scene, worker, worker_id);
    int x = scene->worker_presentation_positions[worker_id].x;
    const int y = scene->worker_presentation_positions[worker_id].y;
    const int direction = worker->facing == BUILDING_CLOCK_FACING_LEFT ? -1 : 1;
    const bool bottle_break = worker->state == BUILDING_CLOCK_WORKER_DRINK && worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE;
    const bool tea_break = worker->site_activity == BUILDING_CLOCK_UPKEEP_TEA && worker->site_phase == BUILDING_CLOCK_UPKEEP_WORK && worker->state == BUILDING_CLOCK_WORKER_DRINK;
    const bool smoking = worker->state == BUILDING_CLOCK_WORKER_SMOKE;
    const uint32_t break_ms = break_elapsed_ms(worker);
    const break_pose_t break_gesture = bottle_break && worker->throw_forward ? forward_throw_pose(break_ms) : bottle_break || smoking ? break_pose(worker->state, break_ms) : (break_pose_t){0};
    const bool head_tilt = bottle_break && break_ms >= 500U && break_ms < 1400U;
    const bool climbing = worker->state == BUILDING_CLOCK_WORKER_CLIMB;
    climbing_ladder_t ladder = {0};
    const bool rung_grip = climbing_ladder(scene, worker, &ladder);
    const bool moving = worker->state == BUILDING_CLOCK_WORKER_WALK || worker->state == BUILDING_CLOCK_WORKER_PUSH ||
                        (worker->reserved_edge_id < scene->world->navigation.edge_count && worker->state != BUILDING_CLOCK_WORKER_WAIT);
    const bool sitting = worker->state == BUILDING_CLOCK_WORKER_REST;
    const bool dangling = sitting && dangling_rest_pose(scene, worker_id);
    const bool clearing = worker->state == BUILDING_CLOCK_WORKER_CLEAR_DEBRIS;
    const bool carrying = worker->carried_load_id < BUILDING_CLOCK_MAX_LOADS || worker->carried_debris_id < BUILDING_CLOCK_MAX_DEBRIS_PIECES;
    const bool staging_pose = staging_work_pose(scene, worker_id);
    const bool watching_pose = worker->state == BUILDING_CLOCK_WORKER_WATCH && !carrying && worker->rope.phase == BUILDING_CLOCK_ROPE_NONE;
    const uint8_t observed =
        watching_pose && worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE && worker->current_job_id == BUILDING_CLOCK_INVALID_ID && worker->route_purpose == BUILDING_CLOCK_WORKER_ROUTE_NONE
            ? worker->observed_digit_id
            : BUILDING_CLOCK_INVALID_ID;
    const bool binoculars = observed < BUILDING_CLOCK_DIGIT_COUNT && scene->state.digits[observed].lifecycle != BUILDING_CLOCK_DIGIT_STABLE &&
                            scene->state.digits[observed].lifecycle != BUILDING_CLOCK_DIGIT_COMPLETE &&
                            ((building_clock_rect_center(scene->world->digit_work_areas[observed].envelope).x < worker->position.x) == (direction < 0));
    binocular_gesture_t optics = {0};
    if (binoculars) {
        const building_clock_rect_t envelope = scene->world->digit_work_areas[observed].envelope;
        const building_clock_point_t focus = {(int16_t)(direction > 0 ? envelope.x + 7 : envelope.x + envelope.width - 7), (int16_t)(envelope.y + 8)};
        optics = binocular_gesture(x, y, direction, focus, worker->state_elapsed_ms);
    }
    const bool winching =
        worker->state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY && worker->tended_builder_id < scene->state.worker_count && scene->state.workers[worker->tended_builder_id].rope.moved_vertically;
    const bool upkeep_work = worker->site_activity != BUILDING_CLOCK_UPKEEP_NONE && worker->site_phase == BUILDING_CLOCK_UPKEEP_WORK && worker->state != BUILDING_CLOCK_WORKER_WATCH;
    const uint64_t gesture_ms = upkeep_work ? worker->site_elapsed_ms : job != NULL ? worker->state_elapsed_ms : scene->state.elapsed_ms + worker_id * 271U;
    const int work_stroke = work_triangle(gesture_ms, 880U, 5);
    const bool reviewed_work_arms =
        clearing || staging_pose || sitting || watching_pose || winching ||
        (worker->state == BUILDING_CLOCK_WORKER_HAMMER && !(job != NULL && job->kind == BUILDING_CLOCK_JOB_PLACE_SECTION && worker->rope.phase == BUILDING_CLOCK_ROPE_WORK)) ||
        worker->site_activity == BUILDING_CLOCK_UPKEEP_SURVEY || worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_TRANSFER ||
        (worker->state == BUILDING_CLOCK_WORKER_INSPECT && worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE) ||
        (upkeep_work && worker->site_activity != BUILDING_CLOCK_UPKEEP_TEA && worker->site_activity != BUILDING_CLOCK_UPKEEP_SURVEY);
    const bool basket_carry = two_handed_carry(scene, worker_id);
    const bool sack_sling = slung_debris(scene, worker_id);
    const bool toolbox_grip = toolbox_handle_carry(worker);
    const bool rope_reel = rope_reel_pose(worker);
    const bool rope_pull = rope_long_pull_pose(worker);
    const int pull_stroke = rope_pull ? rope_pull_stroke(worker) : 0;
    const bool waiting_pose = folded_wait_pose(worker);
    const unsigned wait_ms = worker->state_elapsed_ms % 4800U;
    const bool arms_folded = waiting_pose && wait_ms >= 1000U && wait_ms < 3400U;
    const bool passing_tuck = worker->passing_side != 0 && worker->state == BUILDING_CLOCK_WORKER_WALK && worker->rope.phase == BUILDING_CLOCK_ROPE_NONE && !carrying && !toolbox_grip;
    /* Feet remain on the real surface. The upper body sways a few logical
     * pixels; rendering does not alter graph position, cargo or movement speed. */
    const bool drunken_walk = worker->drunk_until_ms > scene->state.elapsed_ms && worker->state == BUILDING_CLOCK_WORKER_WALK && worker->rope.phase == BUILDING_CLOCK_ROPE_NONE;
    static const int8_t sway[12] = {0, 1, 2, 2, 1, 0, -1, -2, -2, -1, 0, 0};
    static const uint8_t tempos[8] = {110, 140, 100, 160, 120, 130, 180, 90};
    const unsigned wobble_frame = drunken_walk ? (unsigned)((scene->state.elapsed_ms / tempos[study % 8U] + worker_id * 3U) % 12U) : 0U;
    const int sway_x = drunken_walk ? sway[wobble_frame] * (study == 2U || study == 5U ? 2 : 1) : 0;
    x += sway_x;
    const bool crane_loading = job != NULL && job->kind == BUILDING_CLOCK_JOB_OPERATE_CRANE && carrying;
    const unsigned staging_progress = staging_pose ? work_action_progress(worker, job) : 0U;
    const int crouch = sitting                                                                 ? 4
                       : staging_pose                                                          ? (int)(staging_progress < 500U ? staging_progress : 1000U - staging_progress) * 3 / 500
                       : clearing                                                              ? (work_stroke < 3 ? 2 : 0)
                       : upkeep_work && worker->site_activity == BUILDING_CLOCK_UPKEEP_TIGHTEN ? 2
                       : crane_loading && frame < 4U                                           ? 3
                                                                                               : 0;
    const int head_y = y - 16 + crouch + (watching_pose && !binoculars && work_stroke >= 4 ? 1 : 0) + (drunken_walk && (study == 3U || study == 6U) && wobble_frame < 3U ? 1 : 0);
    const building_clock_draw_color_t uniform = design == 0U ? uniforms[worker_id % 3U] : coats[design - 1U];
    const building_clock_draw_color_t helmet = design == 0U ? worker_id == 0U ? COLOR_WORKER : COLOR_LADDER : hats[design - 1U];
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : skins[design - 1U];
    if (draw_retaliation_pose(renderer, scene, worker_id, x - sway_x, y, uniform, helmet, skin, 0U))
        return;
    if (worker->balance.duration_ms != 0U) {
        draw_rope_equipment(renderer, scene, worker_id);
        draw_balance_pose(renderer, worker, scene->state.elapsed_ms, x - sway_x, y, uniform, helmet, skin, design, study);
        draw_worker_debris(renderer, scene, worker, job, x - sway_x, y, direction);
        return;
    }
    if (worker->presence == BUILDING_CLOCK_WORKER_ACCIDENT && scene->state.accident.phase >= BUILDING_CLOCK_ACCIDENT_STUMBLE) {
        const int flail = (int)(scene->state.accident.elapsed_ms / 100U % 3U) - 1;
        const int lean = scene->state.accident.phase == BUILDING_CLOCK_ACCIDENT_STUMBLE ? direction * 2 : 0;
        fill_rect(renderer, x - 2 + lean, y - 11, 5, 7, uniform);
        fill_rect(renderer, x - 2 + lean * 2, y - 17, 5, 5, skin);
        fill_rect(renderer, x - 3 + lean * 2, y - 19, 7, 2, helmet);
        fill_rect(renderer, x - 4 + lean * 2, y - 17, 9, 1, helmet);
        fill_rect(renderer, x + direction * 2 + lean * 2, y - 16, 1, 1, COLOR_BACKGROUND);
        fill_rect(renderer, x + direction + lean * 2, y - 13, 2, 2, COLOR_BACKGROUND);
        draw_limb(renderer, x - 2 + lean, y - 10, x - 6, y - 13 + flail * 2, skin);
        draw_limb(renderer, x + 2 + lean, y - 10, x + 7, y - 13 - flail * 2, skin);
        draw_limb(renderer, x - 1, y - 4, x - 3 - flail, y, COLOR_BOOTS);
        draw_limb(renderer, x + 2, y - 4, x + 4 + flail, y - 1, COLOR_BOOTS);
        return;
    }
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : design == 1U ? (building_clock_draw_color_t){171, 107, 100, 255} : design == 3U || design == 5U ? COLOR_LADDER : uniform;
    if (sack_sling)
        draw_sling_sack(renderer, x - direction * 5, y - 4 - (frame % 4U == 1U ? 1 : 0));
    draw_rope_equipment(renderer, scene, worker_id);
    /* Hard hat, shaded face, nose and tiny moustache distinguish these workers
     * from pale markers even when backed by orange masonry. */
    if (head_tilt) {
        /* Turn the whole head and brim, not just the bottle. */
        fill_rect(renderer, x - 3, head_y + 1, 6, 6, skin);
        fill_rect(renderer, x + direction * 3, head_y + 1, 2, 2, skin);
        fill_rect(renderer, x + direction, head_y + 2, 1, 1, COLOR_BACKGROUND);
        fill_rect(renderer, x - 3, head_y - 2, 6, 3, COLOR_BOOTS);
        if (design == 3U) {
            fill_rect(renderer, x - direction * 2 - 1, head_y - 2, 5, 2, helmet);
            draw_limb(renderer, x - direction * 4, head_y + 1, x + direction * 3, head_y - 1, helmet);
            set_color(renderer, helmet);
            (void)building_clock_draw_line(renderer, x + direction * 3, head_y - 1, x + direction * 6, head_y - 3);
        } else {
            fill_rect(renderer, x - direction * 2 - 1, head_y - 3, 5, 3, helmet);
            draw_limb(renderer, x - direction * 5, head_y + 3, x + direction * 4, head_y - 1, helmet);
        }
        fill_rect(renderer, x + direction * 3, head_y + 4, 2, 2, COLOR_BACKGROUND);
    } else {
        fill_rect(renderer, x - 4, head_y - 1, 8, 4, COLOR_BOOTS);
        if (design == 3U) {
            /* Soft flat cap, with its peak pointing toward the work. */
            fill_rect(renderer, x - 4, head_y - 1, 8, 3, helmet);
            fill_rect(renderer, x - 3, head_y - 2, 5, 2, helmet);
            fill_rect(renderer, x + (direction > 0 ? 2 : -6), head_y + 1, 5, 1, helmet);
        } else {
            const int crown = design == 1U ? 8 : design == 2U ? 4 : 6;
            const int brim = design == 1U ? 13 : design == 2U ? 9 : 11;
            fill_rect(renderer, x - crown / 2, head_y - 2, crown, 3, helmet);
            fill_rect(renderer, x - brim / 2, head_y + 1, brim, 2, helmet);
        }
        const int jaw = design == 1U ? 7 : design == 2U ? 4 : 5;
        fill_rect(renderer, x - jaw / 2, head_y + 3, jaw, 4, skin);
        fill_rect(renderer, x + direction * 3, head_y + 4, design == 2U ? 3 : 2, 2, skin);
        fill_rect(renderer, x + direction, head_y + 3, 1, 1, COLOR_BACKGROUND);
    }
    if (sitting && frame == 0U)
        fill_rect(renderer, x + direction, head_y + 3, 2, 1, COLOR_BOOTS);
    if (design == 0U && (worker_id & 1U) == 0U)
        fill_rect(renderer, x + direction, head_y + 5, 3, 1, COLOR_BOOTS);
    else if (design == 1U || design == 3U)
        fill_rect(renderer, x - 1, head_y + 5, 5, 1, COLOR_BOOTS);
    else if (design == 4U) {
        fill_rect(renderer, x - 2, head_y + 5, 5, 2, COLOR_WORKER);
        fill_rect(renderer, x - 1, head_y + 7, 3, 1, COLOR_WORKER);
    } else if (design == 5U) {
        fill_rect(renderer, x - 2, head_y + 3, 6, 2, COLOR_BOOTS);
        fill_rect(renderer, x - 1, head_y + 3, 1, 1, COLOR_WORKER);
        fill_rect(renderer, x + 2, head_y + 3, 1, 1, COLOR_WORKER);
    }
    const int shoulder = worker->passing_side != 0 ? 2 : design == 1U ? 4 : design == 2U ? 2 : 3;
    fill_rect(renderer, x - shoulder, y - 10 + crouch, shoulder * 2 + 1, 6, uniform);
    if (design == 1U || design == 5U) {
        fill_rect(renderer, x - shoulder, y - 10 + crouch, shoulder * 2 + 1, 2, sleeve);
        fill_rect(renderer, x - 1, y - 10 + crouch, 3, 5, uniform);
    } else if (design == 2U) {
        fill_rect(renderer, x - 1, y - 11 + crouch, 3, 2, hats[2]);
        fill_rect(renderer, x, y - 9 + crouch, 1, 4, COLOR_WORKER);
    } else if (design == 3U) {
        fill_rect(renderer, x - 1, y - 10 + crouch, 3, 4, sleeve);
        fill_rect(renderer, x, y - 9 + crouch, 1, 1, COLOR_BOOTS);
    } else {
        fill_rect(renderer, x - 2, y - 10 + crouch, 1, 4, COLOR_WORKER);
        fill_rect(renderer, x + 2, y - 10 + crouch, 1, 4, COLOR_WORKER);
    }
    fill_rect(renderer, x, y - 6 + crouch, 2, 2, COLOR_STEEL_DARK);
    const int leg = moving && !climbing ? stride[frame] : 1;
    const int foot_y = climbing ? (frame < 4U ? -3 : 0) : 0;
    const int feet_x = x - sway_x;
    if (rope_pull) {
        /* W9 G: one tucked knee follows the long arm pull along the rope. */
        draw_limb(renderer, x - direction, y - 5, x - direction * 5, y - 5, uniform);
        draw_limb(renderer, x - direction * 5, y - 5, x - direction * 4, y - 2, uniform);
        fill_rect(renderer, x - direction * 4 - 1, y - 2, 4, 2, COLOR_BOOTS);
        draw_limb(renderer, x + direction, y - 5, x + direction * 6, y - 7 + pull_stroke / 2, uniform);
        draw_limb(renderer, x + direction * 6, y - 7 + pull_stroke / 2, x + direction * 4, y - 4 + pull_stroke / 2, uniform);
        fill_rect(renderer, x + direction * 4 - 1, y - 4 + pull_stroke / 2, 4, 2, COLOR_BOOTS);
    } else if (rope_reel && worker->position.y > worker->rope.anchor.y) {
        /* Suspended horizontal travel: sit in the harness, not a walk in air. */
        draw_limb(renderer, x - 1, y - 5, x - direction * 5, y - 4, uniform);
        draw_limb(renderer, x - direction * 5, y - 4, x - direction * 4, y - 1, uniform);
        fill_rect(renderer, x - direction * 4 - 1, y - 1, 4, 2, COLOR_BOOTS);
        draw_limb(renderer, x + 1, y - 5, x + direction * 5, y - 3, uniform);
        draw_limb(renderer, x + direction * 5, y - 3, x + direction * 4, y, uniform);
        fill_rect(renderer, x + direction * 4 - 1, y, 4, 2, COLOR_BOOTS);
    } else if (dangling) {
        /* Q8 B: seated on the platform front, one boot swings below it. */
        const int lift = work_triangle(worker->state_elapsed_ms, 1600U, 3);
        fill_rect(renderer, x - 4, y - 1, 9, 3, uniform);
        for (int side = -1; side <= 1; side += 2) {
            const int knee_x = x + direction * side * 3, knee_y = y + 4;
            const int ankle_x = knee_x + direction, ankle_y = y + 9 - (side > 0 ? lift : 0);
            draw_limb(renderer, x + side, y, knee_x, knee_y, uniform);
            draw_limb(renderer, knee_x, knee_y, ankle_x, ankle_y, uniform);
            fill_rect(renderer, ankle_x - 1, ankle_y, 4, 2, COLOR_BOOTS);
        }
    } else if (waiting_pose) {
        const int lift = arms_folded && wait_ms / 240U % 2U == 0U ? -1 : 0;
        draw_limb(renderer, x - direction, y - 5, x - direction * 3, y, uniform);
        draw_limb(renderer, x + direction, y - 5, x + direction * 3, y + lift, uniform);
        fill_rect(renderer, x - direction * 3 - 1, y, 4, 2, COLOR_BOOTS);
        fill_rect(renderer, x + direction * 3 - 1, y + lift, 4, 2, COLOR_BOOTS);
    } else if (rung_grip) {
        draw_rung_grip_climb(renderer, scene, worker, &ladder, x, y, uniform, sleeve, skin);
    } else {
        draw_limb(renderer, x - 1, y - 5 + crouch, feet_x - leg - (sitting ? 3 : 0), y + foot_y, uniform);
        draw_limb(renderer, x + 1, y - 5 + crouch, feet_x + leg + (sitting ? 3 : 0), y + (climbing ? -3 - foot_y : 0), uniform);
        fill_rect(renderer, feet_x - leg - 1 - (sitting ? 3 : 0), y + foot_y, 4, 2, COLOR_BOOTS);
        fill_rect(renderer, feet_x + leg - 1 + (sitting ? 3 : 0), y + (climbing ? -3 - foot_y : 0), 4, 2, COLOR_BOOTS);
    }
    int left_x = x - 5, left_y = y - 6 + crouch, right_x = x + 5, right_y = y - 6 + crouch;
    if (climbing) {
        left_y = y - (frame < 4U ? 14 : 7);
        right_y = y - (frame < 4U ? 7 : 14);
    } else if (worker->site_activity != BUILDING_CLOCK_UPKEEP_NONE && worker->site_phase == BUILDING_CLOCK_UPKEEP_WORK && worker->state != BUILDING_CLOCK_WORKER_WATCH) {
        if (worker->site_activity == BUILDING_CLOCK_UPKEEP_SWEEP) {
            const int brush_x = x + direction * (8 + work_stroke);
            right_x = x + direction * (5 + work_stroke);
            right_y = y - 6;
            left_x = right_x - direction * 2;
            left_y = y - 9;
            draw_limb(renderer, x + direction * 3, y - 11, brush_x, y, COLOR_ROPE);
            fill_rect(renderer, brush_x - 4, y - 1, 8, 2, COLOR_BOOTS);
            if (work_stroke >= 3) {
                fill_rect(renderer, brush_x + direction * 5, y - 2, 2, 1, COLOR_ROPE);
                fill_rect(renderer, brush_x + direction * 8, y - 3, 1, 1, COLOR_BOOTS);
            }
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_TIGHTEN) {
            /* Kneel to a real beam joint; no hammering imaginary head-height air. */
            right_x = x + direction * (6 + work_stroke / 2);
            right_y = y - 1;
            left_x = x + direction * 3;
            left_y = y - 5;
            draw_limb(renderer, right_x, right_y, right_x + direction * 3, y + 3 - work_stroke, COLOR_STEEL);
            fill_rect(renderer, x + direction * 9, y + 2, 2, 2, COLOR_WORKER);
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_PLAN) {
            const uint8_t partner_id = worker->site_partner_id;
            if (partner_id < scene->state.worker_count && scene->state.workers[partner_id].site_phase == BUILDING_CLOCK_UPKEEP_WORK) {
                const building_clock_worker_t* partner = &scene->state.workers[partner_id];
                /* A shared folded drawing is passed hand to hand, never thrown.
                 * Only one copy is drawn; both workers reach towards it. */
                const uint16_t together_ms = worker->site_elapsed_ms < partner->site_elapsed_ms ? worker->site_elapsed_ms : partner->site_elapsed_ms;
                left_x = x + direction * 4;
                left_y = y - 6;
                right_x = x + direction * 9;
                right_y = y - 9;
                if (worker_id < partner_id) {
                    int handoff = together_ms < 1500U ? 0 : together_ms > 2500U ? 1000 : (int)together_ms - 1500;
                    const int paper_x = (x + partner->position.x) / 2 + direction * (-2 + handoff * 6 / 1000);
                    fill_rect(renderer, paper_x - 4, y - 10, 9, 6, COLOR_WORKER);
                    fill_rect(renderer, paper_x - 2, y - 9, 1, 4, COLOR_STEEL);
                    fill_rect(renderer, paper_x, y - 8, 3, 1, COLOR_STEEL_DARK);
                    fill_rect(renderer, right_x, right_y - (frame < 4U ? 2 : 0), 3, 1, COLOR_ROPE);
                }
            }
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_TEA) {
            /* Fit the approved six-second studies inside the existing tea
             * break. No action duration or simulation state is changed. */
            draw_tea_gesture(renderer, x, y, direction, (uint32_t)worker->site_elapsed_ms * 3U / 2U, tea_variant(scene, worker_id), uniform, sleeve, skin);
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_SURVEY) {
            const uint32_t ms = worker->site_elapsed_ms;
            const bool steady = ms >= 1600U && ms < 3000U;
            right_x = x + direction * 7;
            right_y = y - 16;
            left_x = x + direction * (steady ? 7 : 4);
            left_y = y - (steady ? 5 : 7);
            draw_plumb_line(renderer, x, y, direction, ms);
        } else {
            left_x = x + direction * 4;
            right_x = x + direction * (5 + (int)(gesture_ms / 400U % 3U));
            left_y = right_y = y - 5;
            right_y -= work_stroke;
            draw_toolbox(renderer, x + direction * 10, y, worker->site_elapsed_ms > 300U && worker->site_elapsed_ms < 2800U);
            draw_limb(renderer, right_x, right_y, right_x, right_y - 4, COLOR_STEEL);
        }
    } else if (worker->state == BUILDING_CLOCK_WORKER_HAMMER) {
        const int target_x = worker->rope.phase == BUILDING_CLOCK_ROPE_WORK ? worker->rope.work_position.x : x + direction * 8;
        const int target_y = worker->rope.phase == BUILDING_CLOCK_ROPE_WORK ? worker->rope.work_position.y - 8 : y - 9;
        if (job != NULL && job->kind == BUILDING_CLOCK_JOB_PLACE_SECTION && worker->rope.phase == BUILDING_CLOCK_ROPE_WORK) {
            building_clock_rect_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
            const uint8_t digit = job->subject.digit_id;
            const building_clock_section_state_t* section = &scene->state.digits[digit].incoming.sections[job->subject.section_id];
            const uint8_t count = building_clock_section_visible_bricks(scene->world->digit_work_areas[digit].envelope, scene->state.digits[digit].incoming.numeral, section->kind, bricks);
            uint32_t duration = count > 0U ? job->action_duration_ms / count : 100U;
            if (duration < 100U)
                duration = 100U;
            uint32_t progress = worker->state_elapsed_ms * 1000U / duration;
            if (progress > 1000U)
                progress = 1000U;
            const int start_x = x + direction * 6, start_y = y - 8;
            right_x = start_x + (target_x - start_x) * (int)progress / 1000;
            right_y = start_y + (target_y - start_y) * (int)progress / 1000;
            left_x = target_x;
            left_y = target_y + 3;
            draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(right_x - 3), (int16_t)(right_y - 2), 6U, 4U}, COLOR_MASONRY_LIGHT);
            fill_rect(renderer, left_x - 2, left_y, 6, 1, COLOR_STEEL);
        } else {
            const hammer_gesture_t hammer = hammer_gesture(x, y, direction, target_x, target_y, worker->state_elapsed_ms);
            right_x = hammer.hand_x;
            right_y = hammer.hand_y;
            left_x = target_x;
            left_y = target_y + 2;
            draw_limb(renderer, right_x, right_y, right_x + hammer.handle_x, right_y - 4, COLOR_BOOTS);
            fill_rect(renderer, right_x + hammer.handle_x - 2, right_y - 6, 6, 3, COLOR_STEEL);
            if (hammer.impact) {
                fill_rect(renderer, target_x + direction * 3, target_y - 3, 2, 2, COLOR_WORKER_ACTION);
                fill_rect(renderer, target_x + direction * 5, target_y, 1, 1, COLOR_WORKER_ACTION);
            }
        }
    } else if (worker->state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY && job != NULL && job->kind == BUILDING_CLOCK_JOB_OPERATE_CRANE) {
        const bool loading = worker->carried_load_id < BUILDING_CLOCK_MAX_LOADS;
        left_x = x + direction * 5;
        right_x = x + direction * (frame < 4U ? 7 : 10);
        left_y = right_y = y - (loading ? 4 : 8);
        if (!loading) {
            fill_rect(renderer, x + direction * 7 - 3, y - 10, 7, 7, COLOR_CRANE_DARK);
            fill_rect(renderer, x + direction * 7 - 2, y - 9, 3, 2, COLOR_STEEL);
            fill_rect(renderer, right_x, right_y - 1, 1, 4, COLOR_WORKER);
        }
    } else if (winching) {
        fill_rect(renderer, x + 3, y - 7, 9, 6, COLOR_BOOTS);
        fill_rect(renderer, x + 4, y - 6, 7, 2, COLOR_ROPE);
        draw_limb(renderer, x + 7, y - 4, x + 7 + (frame < 4U ? 3 : -3), y - 4 + (frame % 4U < 2U ? -3 : 3), COLOR_LADDER);
        right_x = x + 7 + (frame < 4U ? 3 : -3);
        right_y = y - 4 + (frame % 4U < 2U ? -3 : 3);
        left_x = right_x - 2;
        left_y = y - 7;
    } else if (clearing) {
        /* W12 B: a low scoop rather than a two-frame full-height shovel. */
        right_x = x + direction * (5 + work_stroke);
        right_y = y - 3 - work_stroke / 2;
        left_x = x + direction * 3;
        left_y = y - 9;
        draw_limb(renderer, left_x, y - 11, right_x + direction * 5, right_y + 5, COLOR_ROPE);
        fill_rect(renderer, right_x + direction * 5 - 3, right_y + 4, 6, 3, COLOR_STEEL);
        if (work_stroke >= 4)
            fill_rect(renderer, right_x + direction * 5, right_y + 3, 2, 2, COLOR_MASONRY_LIGHT);
    } else if (worker->state == BUILDING_CLOCK_WORKER_INSPECT) {
        left_x = x + direction * 5;
        left_y = y - 8;
        const building_clock_point_t hand = draw_inspection_clipboard(renderer, x, y, direction, worker->state_elapsed_ms);
        right_x = hand.x;
        right_y = hand.y;
    } else if (worker->state == BUILDING_CLOCK_WORKER_CELEBRATE) {
        left_x = x - 6;
        right_x = x + 6;
        left_y = y - 16 - (int)(frame % 3U);
        right_y = y - 18 + (int)(frame % 3U);
    } else if (bottle_break || smoking) {
        right_x = x + direction * break_gesture.hand_x;
        right_y = y + break_gesture.hand_y;
    } else if (sitting) {
        if (dangling) {
            left_x = x - direction * 5;
            right_x = x + direction * 5;
            left_y = right_y = y + 1;
        } else {
            fill_rect(renderer, x - 5, y - 3, 11, 3, COLOR_BOOTS);
            left_x = x - direction * 4;
            left_y = y - 2;
            right_x = x - direction * 3;
            right_y = y - 6 + work_stroke / 2;
        }
    } else if (binoculars) {
        left_x = optics.far_hand.x;
        left_y = optics.far_hand.y;
        right_x = optics.near_hand.x;
        right_y = optics.near_hand.y;
    } else if (watching_pose) {
        left_x = x - direction * 4;
        left_y = y - 6;
        right_x = x + direction * 7;
        right_y = y - 10 - work_stroke;
    } else if (worker->state == BUILDING_CLOCK_WORKER_WAIT || worker->state == BUILDING_CLOCK_WORKER_WATCH || worker->state == BUILDING_CLOCK_WORKER_AVOID_DANGER) {
        right_x = x + direction * 5;
        right_y = frame < 4U ? head_y + 2 : y - 6;
        if (worker->state == BUILDING_CLOCK_WORKER_WAIT && !waiting_pose && frame == 0U) {
            /* A boot tap and a look towards the blocked route, not a UI icon. */
            fill_rect(renderer, x + direction * 4, y - 1, 3, 2, COLOR_BOOTS);
        }
    } else if (worker->state == BUILDING_CLOCK_WORKER_PUSH) {
        left_x = x + direction * 8;
        right_x = x + direction * 10;
        left_y = right_y = y - 7;
    } else if (carrying_upkeep_tool(worker)) {
        right_x = x + direction * 7;
        right_y = toolbox_grip ? y - 7 : y - 5 + (moving ? (int)(frame % 2U) : 0);
        draw_toolbox(renderer, right_x, toolbox_grip ? y : right_y + 4, worker->site_activity == BUILDING_CLOCK_UPKEEP_CHECK_TOOLS && !moving);
    } else if (staging_pose) {
        const uint8_t load_id = job->subject.object_id;
        const building_clock_point_t hand = scene->state.loads[load_id].status == BUILDING_CLOCK_LOAD_CARRIED ? staging_load_position(scene, worker_id, load_id) : scene->state.loads[load_id].position;
        right_x = hand.x + direction * 3;
        right_y = hand.y + 2;
        left_x = hand.x - direction * 3;
        left_y = hand.y + 2;
    } else if (worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_TRANSFER) {
        right_x = x + direction * (6 + work_stroke / 2);
        right_y = y - 10 + work_stroke;
        left_x = x + direction * 6;
        left_y = y - 6;
    } else if (carrying || (job != NULL && job->kind == BUILDING_CLOCK_JOB_STAGE_MATERIAL)) {
        right_x = x + direction * 6;
        right_y = y - 6 + (int)(frame % 3U);
        left_x = x - direction * 4;
        left_y = y - 6;
    } else if (moving) {
        left_x -= stride[frame];
        right_x += stride[frame];
        if (drunken_walk) {
            /* A balancing gesture rather than stretched limbs or hiccup icons. */
            left_x -= sway_x > 0 ? 1 : 0;
            right_x += sway_x < 0 ? 1 : 0;
            left_y -= sway_x > 0 ? 2 : 0;
            right_y -= sway_x < 0 ? 2 : 0;
            if (study == 4U || study == 7U) {
                left_y -= 2;
                right_y -= 2;
            }
        }
    }
    if (scene->state.animals.phase == BUILDING_CLOCK_ANIMALS_DROP && worker_id == scene->state.animals.dropper_worker_id && scene->state.animals.phase_elapsed_ms < 450U &&
        abs(x - scene->state.animals.drop_origin.x) < 12) {
        const int drop_direction = scene->state.animals.drop_origin.x < worker->position.x ? -1 : 1;
        right_x = x + drop_direction * 7;
        right_y = y - 8 + (int)scene->state.animals.phase_elapsed_ms / 200;
    }
    if (sack_sling) {
        draw_limb(renderer, x - direction * 5, y - 7, x + direction * 3, y - 10, COLOR_ROPE);
        draw_limb(renderer, x + direction * 3, y - 10, x - direction * 3, y - 4, COLOR_ROPE);
    }
    if (rope_pull) {
        const int hand_y = y - 19 + pull_stroke * 2;
        const int elbow_y = y + (-28 + pull_stroke * 2) / 2;
        draw_limb(renderer, x, y - 5, x, hand_y, COLOR_ROPE);
        fill_rect(renderer, x - 1, y - 8, 3, 5, COLOR_STEEL);
        draw_limb(renderer, x - direction * 2, y - 9, x - direction * 4, y - 8, uniform);
        draw_limb(renderer, x - direction * 4, y - 8, x - direction, y - 11, sleeve);
        fill_rect(renderer, x - direction, y - 11, 2, 2, skin);
        draw_limb(renderer, x + direction * 2, y - 9, x + direction * 5, elbow_y, uniform);
        draw_limb(renderer, x + direction * 5, elbow_y, x, hand_y, sleeve);
        fill_rect(renderer, x, hand_y, 2, 2, skin);
    } else if (rope_reel) {
        /* W8 E: brace the controller with one hand and turn it with the other.
         * The position-driven beat stops when the builder stops travelling. */
        static const int8_t reel_x[4] = {5, 6, 5, 4};
        static const int8_t reel_y[4] = {-10, -9, -8, -9};
        const unsigned beat = (unsigned)((abs(worker->position.x) + abs(worker->position.y)) / 3) % 4U;
        const int hand_x = x + direction * reel_x[beat], hand_y = y + reel_y[beat];
        draw_limb(renderer, x, y - 5, hand_x, hand_y, COLOR_ROPE);
        fill_rect(renderer, x - 1, y - 8, 3, 5, COLOR_STEEL);
        draw_limb(renderer, x - direction * 2, y - 9, x - direction * 4, y - 8, uniform);
        draw_limb(renderer, x - direction * 4, y - 8, x + direction * 3, y - 9, sleeve);
        fill_rect(renderer, x + direction * 3, y - 9, 2, 2, skin);
        draw_limb(renderer, x + direction * 2, y - 9, x + direction * 5, y - 6, uniform);
        draw_limb(renderer, x + direction * 5, y - 6, hand_x, hand_y, sleeve);
        fill_rect(renderer, hand_x, hand_y, 2, 2, skin);
    } else if (waiting_pose) {
        /* W7 D: relax, fold the arms and tap a boot. Cargo and equipment
         * retain their existing grip; no scheduling or wait time is changed. */
        const int back_x = arms_folded ? 2 : -5, back_y = arms_folded ? -7 : -5;
        const int front_x = arms_folded ? -1 : 5, front_y = arms_folded ? -8 : -5;
        const int elbow_y = arms_folded ? -6 : -7;
        draw_limb(renderer, x - direction * 2, y - 9, x - direction * 4, y + elbow_y, uniform);
        draw_limb(renderer, x - direction * 4, y + elbow_y, x + direction * back_x, y + back_y, sleeve);
        fill_rect(renderer, x + direction * back_x, y + back_y, 2, 2, skin);
        draw_limb(renderer, x + direction * 2, y - 9, x + direction * 4, y + elbow_y, uniform);
        draw_limb(renderer, x + direction * 4, y + elbow_y, x + direction * front_x, y + front_y, sleeve);
        fill_rect(renderer, x + direction * front_x, y + front_y, 2, 2, skin);
    } else if (passing_tuck) {
        /* W6 B: tuck both elbows beside the turned torso. Loaded workers
         * retain their basket, sack or toolbox grip instead. */
        draw_limb(renderer, x - direction * 2, y - 9, x - direction * 3, y - 8, uniform);
        draw_limb(renderer, x - direction * 3, y - 8, x - direction * 2, y - 7, sleeve);
        fill_rect(renderer, x - direction * 2, y - 7, 2, 2, skin);
        draw_limb(renderer, x + direction * 2, y - 9, x + direction * 3, y - 8, uniform);
        draw_limb(renderer, x + direction * 3, y - 8, x + direction * 2, y - 7, sleeve);
        fill_rect(renderer, x + direction * 2, y - 7, 2, 2, skin);
    } else if (reviewed_work_arms && !tea_break) {
        draw_work_arm(renderer, x, y + crouch, direction, -2, left_x, left_y, uniform, sleeve, skin);
        draw_work_arm(renderer, x, y + crouch, direction, 2, right_x, right_y, uniform, sleeve, skin);
    } else if (toolbox_grip) {
        const int back_x = -5 + (int)(frame % 3U);
        draw_limb(renderer, x - direction * 2, y - 9, x - direction * 4, y - 6, uniform);
        draw_limb(renderer, x - direction * 4, y - 6, x + direction * back_x, y - 6, sleeve);
        fill_rect(renderer, x + direction * back_x, y - 6, 2, 2, skin);
        draw_limb(renderer, x + direction * 2, y - 9, x + direction * 5, y - 7, uniform);
        draw_limb(renderer, x + direction * 5, y - 7, right_x, right_y, sleeve);
        fill_rect(renderer, right_x, right_y, 2, 2, skin);
    } else if (sack_sling && !climbing) {
        const int back_x = -5 + (int)(frame % 3U);
        draw_limb(renderer, x - direction * 2, y - 9, x - direction * 4, y - 6, uniform);
        draw_limb(renderer, x - direction * 4, y - 6, x + direction * back_x, y - 6, sleeve);
        fill_rect(renderer, x + direction * back_x, y - 6, 2, 2, skin);
        draw_limb(renderer, x + direction * 2, y - 9, x + direction * 5, y - 7, uniform);
        draw_limb(renderer, x + direction * 5, y - 7, x + direction * 4, y - 10, sleeve);
        fill_rect(renderer, x + direction * 4, y - 10, 2, 2, skin);
    } else if (basket_carry) {
        draw_two_handed_carry(renderer, &scene->state.loads[worker->carried_load_id], x, y, direction, uniform, sleeve, skin);
    } else if (!tea_break && !rung_grip) {
        draw_limb(renderer, x - 2, y - 9 + crouch, left_x, left_y, sleeve);
        if (bottle_break || smoking) {
            const int elbow_x = x + direction * break_gesture.elbow_x, elbow_y = y + break_gesture.elbow_y;
            draw_limb(renderer, x + direction * 2, y - 9, elbow_x, elbow_y, uniform);
            draw_limb(renderer, elbow_x, elbow_y, right_x, right_y, sleeve);
        } else {
            draw_limb(renderer, x + 2, y - 9 + crouch, right_x, right_y, sleeve);
        }
        fill_rect(renderer, left_x, left_y, 2, 2, skin);
        fill_rect(renderer, right_x, right_y, 2, 2, skin);
    }
    if (binoculars)
        draw_binoculars(renderer, optics, direction, skin);
    if (bottle_break || smoking)
        draw_break_props(renderer, worker, x, y, direction, break_gesture, study);
    if (carrying && !climbing && !basket_carry && !sack_sling && !staging_pose) {
        fill_rect(renderer, x - 5, y - 5, 11, 2, COLOR_ROPE);
        fill_rect(renderer, x - 5, y - 9, 1, 4, COLOR_ROPE);
        fill_rect(renderer, x + 5, y - 9, 1, 4, COLOR_ROPE);
    }
    if (!sack_sling)
        draw_worker_debris(renderer, scene, worker, job, x, y, direction);
    if (show_id) {
        char label[4];
        (void)snprintf(label, sizeof(label), "%u", worker_id);
        draw_text(renderer, x + 7, y - 20, 1, COLOR_WORKER, label);
    }
}

static inline void draw_worker_design(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, uint8_t worker_id, bool show_id, unsigned design) {
    /* E "One Foot" is the selected balance pose; other actions keep their art. */
    draw_worker_study(renderer, scene, worker_id, show_id, design, scene->state.workers[worker_id].balance.duration_ms != 0U ? 4U : 0U);
}

static inline void draw_worker(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, uint8_t worker_id, bool show_id) {
    /* Stable IDs keep each worker's appearance through job changes/replay.
     * Even IDs wear hard hats; odd IDs wear flat caps. No stored appearance. */
    draw_worker_design(renderer, scene, worker_id, show_id, (worker_id + scene->state.workers[worker_id].incarnation) % 2U == 0U ? 0U : 3U);
}

static inline void draw_navigation(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, const building_clock_render_overlays_t* overlays) {
    const building_clock_nav_graph_t* graph = &scene->world->navigation;
    if (overlays->navigation) {
        for (uint16_t edge = 0U; edge < graph->edge_count; edge++) {
            const building_clock_nav_edge_t* item = &graph->edges[edge];
            building_clock_draw_color_t color = scene->navigation.edge_owner_masks[edge] != 0U ? COLOR_HAZARD : COLOR_STEEL_DARK;
            if (item->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB) {
                color = COLOR_LADDER;
            }
            set_color(renderer, color);
            (void)building_clock_draw_line(renderer, graph->nodes[item->from_node_id].position.x, graph->nodes[item->from_node_id].position.y, graph->nodes[item->to_node_id].position.x,
                                           graph->nodes[item->to_node_id].position.y);
        }
        for (uint8_t node = 0U; node < graph->node_count; node++) {
            const building_clock_point_t position = graph->nodes[node].position;
            const building_clock_draw_color_t color = scene->navigation.node_owner_masks[node] != 0U ? COLOR_HAZARD : COLOR_DEBUG;
            fill_rect(renderer, position.x - 2, position.y - 2, 5, 5, color);
            if (overlays->node_ids) {
                char label[5];
                (void)snprintf(label, sizeof(label), "%u", node);
                draw_text(renderer, position.x + 3, position.y - 8, 1, COLOR_DEBUG, label);
            }
        }
    }
    if (overlays->worker_routes) {
        set_color(renderer, COLOR_WORKER_ACTION);
        for (uint8_t worker = 0U; worker < scene->state.worker_count; worker++) {
            const building_clock_worker_t* state = &scene->state.workers[worker];
            for (uint8_t node = state->route_node_index + 1U; node < state->route_node_count; node++) {
                const building_clock_point_t from = scene->world->navigation.nodes[state->route_node_ids[node - 1U]].position;
                const building_clock_point_t to = scene->world->navigation.nodes[state->route_node_ids[node]].position;
                (void)building_clock_draw_line(renderer, from.x, from.y - 2, to.x, to.y - 2);
            }
        }
    }
}

static inline void draw_debug_areas(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, const building_clock_render_overlays_t* overlays) {
    if (overlays->digit_areas) {
        for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
            outline_rect(renderer, scene->world->digit_work_areas[digit].envelope, COLOR_DEBUG);
            for (uint8_t access = 0U; access < scene->world->digit_work_areas[digit].access_count; access++) {
                const building_clock_point_t point = scene->world->digit_work_areas[digit].access[access].position;
                fill_rect(renderer, point.x - 2, point.y - 2, 5, 5, COLOR_DEBUG);
            }
        }
    }
    if (overlays->hazards) {
        for (uint8_t hazard = 0U; hazard < scene->state.hazard_count; hazard++) {
            outline_rect(renderer, scene->state.hazards[hazard].area, COLOR_HAZARD);
        }
    }
}

static inline void draw_date(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    static const char* const weekdays[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const char* const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    char text[40];
    fill_rect(renderer, 0, scene->world->date_band.y, BUILDING_CLOCK_WORLD_WIDTH, scene->world->date_band.height, (building_clock_draw_color_t){9, 11, 17, 255});
    (void)snprintf(text, sizeof(text), "%s %02u %s %04u", weekdays[scene->state.date.weekday % 7U], scene->state.date.day,
                   months[scene->state.date.month > 0U && scene->state.date.month <= 12U ? scene->state.date.month - 1U : 0U], scene->state.date.year);
    int x = 115;
    for (const char* character = text; *character != '\0'; character++) {
        const char glyph[] = {*character, '\0'};
        const building_clock_draw_color_t color = *character >= '0' && *character <= '9' ? COLOR_STEEL : COLOR_MASONRY_LIGHT;
        draw_text(renderer, x, scene->world->date_band.y + 23, 3, color, glyph);
        x += 6 * 3;
    }
}

static inline void draw_site_feedback(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    for (uint8_t id = 0U; id < BUILDING_CLOCK_RECENT_SITE_EVENTS; id++) {
        const building_clock_site_event_t* event = &scene->state.recent_site_events[id];
        const uint64_t age = scene->state.elapsed_ms - event->elapsed_ms;
        if (event->kind == BUILDING_CLOCK_SITE_NO_EVENT || event->kind == BUILDING_CLOCK_SITE_DIGIT_COMPLETED || age > 700U)
            continue;
        const int phase = (int)(age / 100U);
        const int count = event->kind == BUILDING_CLOCK_SITE_BRICK_SEATED ? 2 : 5;
        for (int puff = 0; puff < count; puff++) {
            const int spread = (puff * 5 + id) % 9 - 4;
            fill_rect(renderer, event->position.x + spread * (phase + 2) / 2, event->position.y - phase / 2 - puff % 3, phase > 4 ? 1 : 2, phase > 4 ? 1 : 2, phase > 3 ? COLOR_BOOTS : COLOR_ROPE);
        }
    }
}

static inline void draw_demon_tail(building_clock_surface_t* renderer, uint32_t age, int x, int y, building_clock_draw_color_t red) {
    static const building_clock_point_t shape[5] = {{0, 0}, {-4, 1}, {-8, 0}, {-10, -3}, {-10, -5}};
    static const int angle[12] = {0, 1, 2, 3, 2, 1, 0, -1, -2, -3, -2, -1};
    static const int cosine[4] = {256, 255, 252, 247}, sine[4] = {0, 22, 44, 66};
    const int step = angle[(age / 60U + 1U) % 12U];
    const int magnitude = abs(step);
    const int c = cosine[magnitude], s = (step < 0 ? -1 : 1) * sine[magnitude];
    building_clock_point_t points[5];
    /* Rotate one fixed silhouette at the hip instead of stretching its joints. */
    for (unsigned point = 0U; point < 5U; point++) {
        const int px = shape[point].x * c - shape[point].y * s;
        const int py = shape[point].x * s + shape[point].y * c;
        points[point] = (building_clock_point_t){(int16_t)((px + (px < 0 ? -128 : 128)) / 256), (int16_t)((py + (py < 0 ? -128 : 128)) / 256)};
    }
    const int root_x = x - 3, root_y = y - 6;
    for (unsigned point = 1U; point < 5U; point++)
        draw_limb(renderer, root_x + points[point - 1U].x, root_y + points[point - 1U].y, root_x + points[point].x, root_y + points[point].y, red);
    const building_clock_point_t tip = points[4], before = points[3];
    const int dx = tip.x - before.x, dy = tip.y - before.y;
    const int span = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    if (span == 0)
        return;
    const int tip_x = root_x + tip.x + dx * 2 / span, tip_y = root_y + tip.y + dy * 2 / span;
    const int side_x = -dy * 2 / span, side_y = dx * 2 / span;
    draw_limb(renderer, tip_x, tip_y, root_x + tip.x + side_x, root_y + tip.y + side_y, red);
    draw_limb(renderer, tip_x, tip_y, root_x + tip.x - side_x, root_y + tip.y - side_y, red);
    draw_limb(renderer, root_x + tip.x + side_x, root_y + tip.y + side_y, root_x + tip.x - side_x, root_y + tip.y - side_y, red);
}

static inline void draw_demon(building_clock_surface_t* renderer, uint32_t age, int x, int y) {
    const building_clock_draw_color_t red = {229, 36, 51, 255}, shade = {139, 29, 49, 255};
    const building_clock_draw_color_t horn = {244, 213, 157, 255}, eye = {248, 231, 111, 255};
    static const int kick[6] = {-2, -1, 1, 2, 1, -1}, flap[6] = {-6, -3, 1, 4, 1, -3};
    const unsigned frame = age / 120U % 6U;
    const int swing = kick[frame], head = y - 15;
    for (int side = -1; side <= 1; side += 2) {
        for (int span = 3; span <= 14; span++) {
            const int top = y - 11 + flap[frame] * span / 14 - span / 3;
            const int depth = 6 - span * 3 / 14, notch = span % 4 == 0 ? 2 : 0;
            fill_rect(renderer, x + side * span, top, 1, depth - notch, shade);
            fill_rect(renderer, x + side * span, top, 1, 1, red);
        }
        draw_limb(renderer, x + side * 3, y - 9, x + side * 14, y - 15 + flap[frame], red);
    }
    draw_demon_tail(renderer, age, x, y, red);
    const int fork_x = x + 10 + swing / 2;
    draw_limb(renderer, fork_x, y - 2, fork_x, y - 24, horn);
    draw_limb(renderer, fork_x - 3, y - 24, fork_x - 3, y - 20, horn);
    draw_limb(renderer, fork_x + 3, y - 24, fork_x + 3, y - 20, horn);
    draw_limb(renderer, fork_x - 3, y - 20, fork_x + 3, y - 20, horn);
    fill_rect(renderer, x - 4, y - 10, 8, 6, red);
    fill_rect(renderer, x - 3, head, 7, 6, red);
    fill_rect(renderer, x - 4, head - 3, 2, 4, horn);
    fill_rect(renderer, x + 3, head - 3, 2, 4, horn);
    fill_rect(renderer, x - 3, head - 4, 1, 2, horn);
    fill_rect(renderer, x + 2, head - 4, 1, 2, horn);
    fill_rect(renderer, x - 2, head + 2, 2, 1, eye);
    fill_rect(renderer, x + 2, head + 2, 2, 1, eye);
    fill_rect(renderer, x, head + 4, 2, 1, COLOR_BACKGROUND);
    draw_limb(renderer, x - 2, y - 10, x - 6, y - 8 + swing, red);
    draw_limb(renderer, x + 3, y - 10, fork_x, y - 9 + swing / 2, red);
    draw_limb(renderer, x - 1, y - 4, x - 3 - swing, y - 1, red);
    draw_limb(renderer, x + 2, y - 4, x + 4 + swing, y - 2, red);
    fill_rect(renderer, x - 4 - swing, y - 1, 3, 2, shade);
    fill_rect(renderer, x + 3 + swing, y - 2, 3, 2, shade);
}

static inline void draw_accident(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene) {
    const building_clock_accident_t* a = &scene->state.accident;
    if (a->phase != BUILDING_CLOCK_ACCIDENT_AFTERMATH)
        return;
    const uint32_t age = a->elapsed_ms - a->impact_ms;
    const building_clock_draw_color_t red = {229, 36, 51, 255};
    for (unsigned id = 0U; id < BUILDING_CLOCK_ACCIDENT_PARTICLES; id++) {
        building_clock_point_t p;
        if (building_clock_accident_particle(a, id, age, &p)) {
            const int size = id % 4U == 0U ? 1 : 2;
            fill_rect(renderer, p.x, p.y - size, size, size, id % 3U == 0U ? (building_clock_draw_color_t){255, 73, 63, 255} : red);
        }
    }
    building_clock_point_t p;
    if (a->cause == BUILDING_CLOCK_DEATH_RETALIATION)
        fill_rect(renderer, a->impact.x - 12, a->impact.y + 1, 25, 2, red);
    else if (age < 100U)
        fill_rect(renderer, a->impact.x - 3, a->impact.y - 2, 7, 2, red);
    if (!building_clock_accident_departure(a, age, &p))
        return;
    const int x = p.x, y = p.y;
    if (!a->heaven) {
        draw_demon(renderer, age, x, y);
        return;
    }
    const unsigned frame = age / 120U % 6U;
    const building_clock_draw_color_t body = {255, 253, 240, 255};
    static const int flap[6] = {-8, -4, 1, 5, 1, -4};
    static const int8_t wing_top[14] = {0, -1, -2, -3, -4, -4, -4, -3, -3, -2, -2, -1, 0, 1};
    static const int8_t wing_bottom[14] = {4, 5, 6, 6, 7, 7, 7, 7, 6, 6, 5, 4, 3, 2};
    for (int side = -1; side <= 1; side += 2) {
        for (int column = 0; column < 14; column++) {
            const int shift = flap[frame] * (column + 1) / 14;
            const int top = y - 11 + wing_top[column] + shift;
            const int bottom = y - 11 + wing_bottom[column] + shift;
            fill_rect(renderer, x + side * (column + 3), top, 1, bottom - top + 1, body);
        }
    }
    fill_rect(renderer, x - 3, y - 24, 7, 1, COLOR_LADDER);
    fill_rect(renderer, x - 4, y - 23, 1, 2, COLOR_LADDER);
    fill_rect(renderer, x + 4, y - 23, 1, 2, COLOR_LADDER);
    fill_rect(renderer, x - 2, y - 11, 5, 7, body);
    fill_rect(renderer, x - 2, y - 17, 6, 5, body);
    /* Angels share one hard-hat silhouette, regardless of the worker's cap. */
    fill_rect(renderer, x - 3, y - 19, 7, 2, body);
    fill_rect(renderer, x + 2, y - 16, 1, 1, COLOR_BACKGROUND);
    fill_rect(renderer, x + 1, y - 13, 3, 1, COLOR_BACKGROUND);
    draw_limb(renderer, x - 2, y - 10, x - 5, y - 6 - (int)frame % 3, body);
    fill_rect(renderer, x - 3, y - 7, 7, 4, body);
    fill_rect(renderer, x - 4, y - 3, 9, 2, body);
    draw_limb(renderer, x + 2, y - 10, x + 6, y - 7 + (int)frame % 2, body);
}
