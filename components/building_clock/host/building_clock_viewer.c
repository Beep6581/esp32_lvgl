#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>

#include "building_clock_accidents.h"
#include "building_clock_animals.h"
#include "building_clock_generator.h"
#include "building_clock_geometry.h"
#include "building_clock_scene.h"
#include "building_clock_world_selection.h"
#include "glcdfont_5x7.h"

#include "building_clock_clock.h"
#include <inttypes.h>
#include <png.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define VIEW_SCALE 2
#define VIEW_STEP_MS 50U
#define DEFAULT_SEED UINT64_C(0x6a09e667f3bcc909)
#define NEXT_SEED_DELTA UINT64_C(0x9e3779b97f4a7c15)
#define DIAGNOSTIC_STAGE_COUNT 5U

typedef enum {
    SCENARIO_STABLE = 0,
    SCENARIO_SINGLE,
    SCENARIO_ROLLOVER,
    SCENARIO_MIDNIGHT,
    SCENARIO_UNFINISHED,
    SCENARIO_ANIMALS,
    SCENARIO_ACCIDENT,
    SCENARIO_COUNT,
} viewer_scenario_t;

typedef struct {
    bool navigation;
    bool node_ids;
    bool locations;
    bool hazards;
    bool worker_routes;
    bool digit_areas;
    bool status;
} viewer_overlays_t;

typedef struct {
    uint64_t root_seed;
    uint32_t generator_version;
    viewer_scenario_t scenario;
    building_clock_world_t world;
    building_clock_world_selection_result_t selection;
    building_clock_simulation_t simulation;
    building_clock_clock_t clock;
    building_clock_scene_snapshot_t scene;
    viewer_overlays_t overlays;
    bool paused;
    bool running;
    uint32_t speed;
    bool manual_crane;
    bool force_animals;
    bool no_animals;
    bool no_accidents;
    bool live_clock;
    bool has_clock_start;
    bool no_preparation;
    building_clock_local_time_t clock_start;
    building_clock_afterlife_t afterlife;
    uint32_t interrupt_at_ms;
    bool interrupt_done;
    uint64_t next_job_refresh_ms;
} viewer_t;

static const SDL_Color COLOR_BACKGROUND = {7, 8, 13, 255};
static const SDL_Color COLOR_STEEL = {105, 122, 193, 255};
static const SDL_Color COLOR_STEEL_DARK = {48, 57, 99, 255};
static const SDL_Color COLOR_LADDER = {238, 206, 105, 255};
static const SDL_Color COLOR_CRANE = {47, 148, 211, 255};
static const SDL_Color COLOR_CRANE_DARK = {26, 63, 102, 255};
static const SDL_Color COLOR_MASONRY = {205, 92, 54, 255};
static const SDL_Color COLOR_MASONRY_LIGHT = {239, 126, 67, 255};
static const SDL_Color COLOR_MASONRY_DARK = {104, 42, 34, 255};
static const SDL_Color COLOR_WORKER = {239, 228, 195, 255};
static const SDL_Color COLOR_WORKER_ACTION = {255, 242, 129, 255};
static const SDL_Color COLOR_HAZARD = {221, 54, 62, 255};
static const SDL_Color COLOR_DEBUG = {76, 215, 199, 255};
static const SDL_Color COLOR_TEXT = {213, 220, 232, 255};
static const SDL_Color COLOR_ROPE = {157, 104, 57, 255};
static const SDL_Color COLOR_SKIN = {226, 169, 116, 255};
static const SDL_Color COLOR_BOOTS = {87, 57, 48, 255};
static const SDL_Color COLOR_BOTTLE = {42, 146, 76, 255};
static const SDL_Color COLOR_BOTTLE_LABEL = {68, 126, 228, 255};
static const SDL_Color COLOR_DRINK = {236, 55, 65, 255};

static const char* topology_name(building_clock_topology_family_t topology) {
    switch (topology) {
    case BUILDING_CLOCK_TOPOLOGY_CONTINUOUS_LOWER_BRANCHES:
        return "CONTINUOUS LOWER";
    case BUILDING_CLOCK_TOPOLOGY_SPLIT_LOWER_RAISED_BRIDGE:
        return "SPLIT + BRIDGE";
    case BUILDING_CLOCK_TOPOLOGY_ASYMMETRIC_LOOP:
        return "ASYMMETRIC LOOP";
    case BUILDING_CLOCK_TOPOLOGY_TWIN_TOWERS:
        return "TWIN TOWERS";
    case BUILDING_CLOCK_TOPOLOGY_CENTRAL_ROUTE_MACHINERY:
        return "CENTRAL MACHINERY";
    default:
        return "UNKNOWN";
    }
}

static const char* lifecycle_name(building_clock_digit_lifecycle_t lifecycle) {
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

static void set_color(SDL_Renderer* renderer, SDL_Color color) {
    (void)SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
}

static void draw_limb(SDL_Renderer* renderer, int x1, int y1, int x2, int y2, SDL_Color color) {
    set_color(renderer, color);
    (void)SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
    (void)SDL_RenderDrawLine(renderer, x1 + 1, y1, x2 + 1, y2);
}

static void fill_rect(SDL_Renderer* renderer, int x, int y, int width, int height, SDL_Color color) {
    const SDL_Rect rect = {.x = x, .y = y, .w = width, .h = height};
    set_color(renderer, color);
    (void)SDL_RenderFillRect(renderer, &rect);
}

static void outline_rect(SDL_Renderer* renderer, building_clock_rect_t area, SDL_Color color) {
    const SDL_Rect rect = {.x = area.x, .y = area.y, .w = area.width, .h = area.height};
    set_color(renderer, color);
    (void)SDL_RenderDrawRect(renderer, &rect);
}

static void draw_text(SDL_Renderer* renderer, int x, int y, int scale, SDL_Color color, const char* text) {
    set_color(renderer, color);
    for (const unsigned char* character = (const unsigned char*)text; *character != 0U; character++) {
        const uint8_t* columns = &glcdfont_5x7[(size_t)(*character) * GLCDFONT_5X7_GLYPH_BYTES];
        for (int column = 0; column < 5; column++) {
            for (int row = 0; row < 7; row++) {
                if ((columns[column] & (uint8_t)(1U << row)) != 0U) {
                    const SDL_Rect pixel = {.x = x + column * scale, .y = y + row * scale, .w = scale, .h = scale};
                    (void)SDL_RenderFillRect(renderer, &pixel);
                }
            }
        }
        x += 6 * scale;
    }
}

static void draw_platforms(SDL_Renderer* renderer, const building_clock_world_t* world) {
    for (uint8_t index = 0U; index < world->platform_count; index++) {
        const building_clock_platform_t* platform = &world->platforms[index];
        const SDL_Rect beam = {.x = platform->x_start, .y = platform->surface_y, .w = platform->x_end - platform->x_start + 1, .h = 10};
        set_color(renderer, COLOR_STEEL_DARK);
        (void)SDL_RenderFillRect(renderer, &beam);
        fill_rect(renderer, beam.x, beam.y, beam.w, 3, COLOR_STEEL);
        fill_rect(renderer, beam.x, beam.y + beam.h - 2, beam.w, 2, COLOR_STEEL);
        for (int x = beam.x + 5; x + 7 < beam.x + beam.w; x += 13) {
            fill_rect(renderer, x, beam.y + 4, 7, 3, COLOR_BACKGROUND);
        }
    }
}

static void draw_ladders(SDL_Renderer* renderer, const building_clock_world_t* world) {
    for (uint8_t index = 0U; index < world->ladder_count; index++) {
        const building_clock_ladder_t* ladder = &world->ladders[index];
        fill_rect(renderer, ladder->x - 4, ladder->top_y, 2, ladder->bottom_y - ladder->top_y + 1, COLOR_LADDER);
        fill_rect(renderer, ladder->x + 3, ladder->top_y, 2, ladder->bottom_y - ladder->top_y + 1, COLOR_LADDER);
        for (int y = ladder->top_y + 3; y < ladder->bottom_y; y += 7) {
            fill_rect(renderer, ladder->x - 3, y, 7, 2, COLOR_LADDER);
        }
    }
}

static void draw_locations(SDL_Renderer* renderer, const building_clock_world_t* world, bool overlay) {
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

static void draw_recovery_sack(SDL_Renderer* renderer, int x, int y) {
    fill_rect(renderer, x - 4, y - 5, 9, 6, COLOR_ROPE);
    fill_rect(renderer, x - 3, y - 7, 7, 3, COLOR_MASONRY_DARK);
    fill_rect(renderer, x - 2, y - 8, 2, 2, COLOR_MASONRY_LIGHT);
    fill_rect(renderer, x + 1, y - 7, 3, 2, COLOR_MASONRY);
    fill_rect(renderer, x - 3, y - 3, 1, 4, COLOR_LADDER);
}

static void draw_load_bundle(SDL_Renderer* renderer, building_clock_point_t position, uint8_t count, SDL_Color color);

static void draw_machinery(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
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
            (void)SDL_RenderDrawLine(renderer, bx - 2, y, bx + 2, y + 6);
            (void)SDL_RenderDrawLine(renderer, bx + 2, y + 6, bx - 2, y + 12);
        }
        fill_rect(renderer, left, by - 2, abs(boom_end - bx) + 1, 2, COLOR_CRANE);
        fill_rect(renderer, left, by + 5, abs(boom_end - bx) + 1, 2, COLOR_CRANE);
        set_color(renderer, COLOR_CRANE);
        for (int x = left; x + 12 < left + abs(boom_end - bx); x += 12) {
            (void)SDL_RenderDrawLine(renderer, x, by + 4, x + 6, by);
            (void)SDL_RenderDrawLine(renderer, x + 6, by, x + 12, by + 4);
        }
        fill_rect(renderer, bx - 7, by - 9, 15, 13, COLOR_CRANE);
        fill_rect(renderer, bx - 4, by - 6, 9, 6, COLOR_CRANE_DARK);
        const building_clock_point_t hook = state->hook_position.x == 0 && state->hook_position.y == 0 ? layout->home_hook_position : state->hook_position;
        fill_rect(renderer, hook.x - 4, by - 3, 9, 9, COLOR_CRANE_DARK);
        fill_rect(renderer, hook.x - 3, by + 3, 7, 3, COLOR_CRANE);
        fill_rect(renderer, hook.x - 3, by - 3, 2, 2, COLOR_STEEL);
        fill_rect(renderer, hook.x + 2, by - 3, 2, 2, COLOR_STEEL);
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
        (void)SDL_RenderDrawLine(renderer, layout->x, layout->stops[0].position.y, layout->x, layout->stops[layout->stop_count - 1U].position.y);
        const uint8_t stop = scene->state.lifts[lift].current_stop_id < layout->stop_count ? scene->state.lifts[lift].current_stop_id : 0U;
        fill_rect(renderer, layout->x - 6, layout->stops[stop].position.y - 3, 13, 5, COLOR_LADDER);
    }
    for (uint8_t route = 0U; route < world->cart_route_count; route++) {
        const building_clock_cart_route_t* cart_route = &world->cart_routes[route];
        for (uint8_t stop = 1U; stop < cart_route->stop_count; stop++) {
            (void)SDL_RenderDrawLine(renderer, cart_route->stops[stop - 1U].position.x, cart_route->stops[stop - 1U].position.y + 5, cart_route->stops[stop].position.x,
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
            const uint8_t visible_sacks = (uint8_t)(cart->rubble_sacks - (unloading ? 1U : 0U));
            for (uint8_t sack = 0U; sack < visible_sacks; sack++) {
                draw_recovery_sack(renderer, position.x - 4 + (sack % 2U) * 8, position.y - 7 - (sack / 2U) * 6);
            }
            if (transferring) {
                const int progress = (int)((uint32_t)cart->transfer_elapsed_ms * 1000U / BUILDING_CLOCK_CART_TRANSFER_MS);
                int y = position.y - 9;
                /* A small service hatch, with the operator standing beside it.
                 * Cargo does not pass invisibly through the bed or girder. */
                fill_rect(renderer, position.x - 4, position.y - 7, 8, 14, COLOR_BACKGROUND);
                set_color(renderer, COLOR_STEEL);
                (void)SDL_RenderDrawLine(renderer, position.x - 4, position.y - 5, position.x - 8, position.y + 1);
                if (cart->pickup_bay_id < world->debris_bay_count) {
                    const building_clock_rect_t bay = world->debris_bays[cart->pickup_bay_id].area;
                    const int bottom = bay.y + 8;
                    y = bottom + (y - bottom) * progress / 1000;
                    fill_rect(renderer, position.x - 1, position.y - 15, 2, 10, COLOR_STEEL);
                    fill_rect(renderer, position.x - 2, position.y - 17, 5, 4, COLOR_BOOTS);
                    /* A hand line actually lifts the sack out of the below-
                     * platform bay. It is equipment, not floating cargo. */
                    set_color(renderer, COLOR_ROPE);
                    (void)SDL_RenderDrawLine(renderer, position.x, position.y - 14, position.x, y - 6);
                    (void)SDL_RenderDrawLine(renderer, position.x, position.y - 14, scene->state.workers[cart->operator_worker_id].position.x + 5, position.y - 8);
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
        (void)SDL_RenderDrawLine(renderer, center - 5, area.y + 11, center - 3, bottom);
        (void)SDL_RenderDrawLine(renderer, center + 4, area.y + 11, center + 2, bottom);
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

static void draw_masonry_brick(SDL_Renderer* renderer, building_clock_rect_t brick, SDL_Color color) {
    fill_rect(renderer, brick.x, brick.y, brick.width, brick.height, color);
    set_color(renderer, COLOR_MASONRY_DARK);
    (void)SDL_RenderDrawLine(renderer, brick.x, brick.y + (int)brick.height - 1, brick.x + (int)brick.width - 1, brick.y + (int)brick.height - 1);
    (void)SDL_RenderDrawLine(renderer, brick.x + (int)brick.width - 1, brick.y + 1, brick.x + (int)brick.width - 1, brick.y + (int)brick.height - 1);
    set_color(renderer, COLOR_MASONRY_LIGHT);
    (void)SDL_RenderDrawLine(renderer, brick.x + 1, brick.y + 1, brick.x + (int)brick.width - 2, brick.y + 1);
}

static void draw_falling_brick(SDL_Renderer* renderer, const building_clock_falling_brick_t* brick) {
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
    SDL_Rect rectangles[14];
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
        rectangles[rectangle_count++] = (SDL_Rect){x + left, y + (int)row, width, (int)(end - row)};
        if (width >= 3) {
            if (top_row < 0) {
                top_row = (int)row;
            }
            bottom_row = (int)end - 1;
        }
        row = end;
    }
    set_color(renderer, COLOR_MASONRY);
    (void)SDL_RenderFillRects(renderer, rectangles, rectangle_count);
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

static void draw_section_at_position(SDL_Renderer* renderer, building_clock_rect_t envelope, uint8_t numeral, building_clock_section_kind_t kind, building_clock_point_t center,
                                     uint16_t progress_per_mille, SDL_Color color) {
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

static void draw_structure(SDL_Renderer* renderer, building_clock_rect_t envelope, const building_clock_digit_structure_t* structure, bool incoming) {
    for (uint8_t index = 0U; index < structure->section_count; index++) {
        const building_clock_section_state_t* section = &structure->sections[index];
        if (section->status == BUILDING_CLOCK_SECTION_ABSENT || (section->status == BUILDING_CLOCK_SECTION_STAGED && section->progress_per_mille == 0U) ||
            section->status == BUILDING_CLOCK_SECTION_FALLING || section->status == BUILDING_CLOCK_SECTION_DEBRIS ||
            (section->status == BUILDING_CLOCK_SECTION_IN_TRANSIT && section->progress_per_mille == 0U)) {
            continue;
        }
        SDL_Color color = COLOR_MASONRY;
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

static void draw_load_bundle(SDL_Renderer* renderer, building_clock_point_t position, uint8_t count, SDL_Color color) {
    for (uint8_t brick = 0U; brick < count; brick++) {
        const building_clock_rect_t bounds = {
            .x = (int16_t)(position.x - 7 + (brick % 2U) * 8),
            .y = (int16_t)(position.y - (brick / 2U) * 6),
            .width = 7,
            .height = 5,
        };
        draw_masonry_brick(renderer, bounds, color);
    }
}

static void draw_loads(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
    /* The hoist works outboard of the girder fronts, not in the workers'
     * walking plane. Keep its taut cable visible across foreground masonry. */
    for (uint8_t id = 0U; id < scene->state.crane_count; id++) {
        const building_clock_crane_t* crane = &scene->state.cranes[id];
        /* One foreground cable path for every phase, including idle/retract.
         * Do not inherit the mast or load's drawing color. */
        set_color(renderer, COLOR_LADDER);
        (void)SDL_RenderDrawLine(renderer, crane->hook_position.x, crane->travel_y - 4, crane->hook_position.x, crane->hook_position.y);
        fill_rect(renderer, crane->hook_position.x - 2, crane->hook_position.y, 5, 3, COLOR_CRANE);
    }
    for (uint8_t load_id = 0U; load_id < BUILDING_CLOCK_MAX_LOADS; load_id++) {
        const building_clock_load_t* load = &scene->state.loads[load_id];
        if (load->status != BUILDING_CLOCK_LOAD_STAGED && load->status != BUILDING_CLOCK_LOAD_CARRIED && load->status != BUILDING_CLOCK_LOAD_SUSPENDED && load->status != BUILDING_CLOCK_LOAD_LANDED) {
            continue;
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
            const bool paired = load->companion_load_id < BUILDING_CLOCK_MAX_LOADS;
            const int x = load->position.x + (paired ? 3 : 0), y = load->position.y;
            const int columns = paired ? 3 : 2, count = paired ? 6 : 3;
            for (int brick = 0; brick < count; brick++) {
                draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x - columns * 4 + brick % columns * 8), (int16_t)(y - brick / columns * 6), 7U, 5U}, COLOR_MASONRY_LIGHT);
            }
            fill_rect(renderer, x - columns * 4 - 1, y + 5, columns * 8 + 1, 2, COLOR_BOOTS);
            set_color(renderer, COLOR_ROPE);
            (void)SDL_RenderDrawLine(renderer, crane->hook_position.x, crane->hook_position.y + 2, x - columns * 4, y + 5);
            (void)SDL_RenderDrawLine(renderer, crane->hook_position.x, crane->hook_position.y + 2, x + columns * 4 - 1, y + 5);
            if (crane->status == BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION) {
                (void)SDL_RenderDrawLine(renderer, x + columns * 4 - 1, y + 5, x + columns * 4 - 1, y + 15);
            }
            continue;
        }
        building_clock_point_t position = load->position;
        if (load->status == BUILDING_CLOCK_LOAD_CARRIED && load->carrier_worker_id < scene->state.worker_count && scene->state.workers[load->carrier_worker_id].state != BUILDING_CLOCK_WORKER_HAMMER) {
            const building_clock_point_t logical = scene->state.workers[load->carrier_worker_id].position;
            const building_clock_point_t presented = scene->worker_presentation_positions[load->carrier_worker_id];
            position.x = (int16_t)(position.x + presented.x - logical.x);
            position.y = (int16_t)(position.y + presented.y - logical.y);
        }
        const SDL_Color color = load->status == BUILDING_CLOCK_LOAD_CARRIED ? COLOR_MASONRY_LIGHT : COLOR_MASONRY;
        uint8_t visible = (uint8_t)load->quantity;
        if (load->placement_progress_per_mille > 0U) {
            visible = (uint8_t)(((uint32_t)visible * (1000U - load->placement_progress_per_mille) + 999U) / 1000U);
        }
        if (load->status == BUILDING_CLOCK_LOAD_CARRIED && load->carrier_worker_id < scene->state.worker_count) {
            const building_clock_worker_t* carrier = &scene->state.workers[load->carrier_worker_id];
            const building_clock_point_t p = scene->worker_presentation_positions[load->carrier_worker_id];
            /* A kit is a brick basket, not a huge prefabricated bar obscuring
             * its carrier. During placement one brick is visibly at the hand. */
            const building_clock_job_t* action = carrier->current_job_id < BUILDING_CLOCK_MAX_JOBS ? &scene->state.jobs[carrier->current_job_id] : NULL;
            if (carrier->state == BUILDING_CLOCK_WORKER_HAMMER && carrier->rope.phase == BUILDING_CLOCK_ROPE_WORK && action != NULL && action->kind == BUILDING_CLOCK_JOB_PLACE_SECTION &&
                action->subject.digit_id == load->digit_id && action->subject.section_id == load->section_id) {
                /* The placing hand below carries this brick to its joint. */
                continue;
            } else {
                const int side = carrier->state == BUILDING_CLOCK_WORKER_CLIMB ? -1 : (carrier->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1);
                const int bx = p.x + side * 7;
                fill_rect(renderer, bx - 5, p.y - 10, 11, 7, COLOR_BOOTS);
                fill_rect(renderer, bx - 5, p.y - 10, 11, 1, COLOR_ROPE);
                for (uint8_t brick = 0U; brick < (visible > 2U ? 2U : visible); brick++) {
                    draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(bx - 4 + brick * 5U), (int16_t)(p.y - 12), 5U, 4U}, color);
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
        if (crane->status != BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION || crane->abort_requested) {
            continue;
        }
        const int x = crane->delivery_position.x, y = crane->delivery_position.y + 16;
        fill_rect(renderer, x - 12, y - 1, 25, 2, COLOR_STEEL_DARK);
        fill_rect(renderer, x - 10, y - 3, 3, 3, COLOR_STEEL);
        fill_rect(renderer, x + 8, y - 3, 3, 3, COLOR_STEEL);
    }
}

static void draw_digits(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene, bool debug) {
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_rect_t envelope = scene->world->digit_work_areas[digit].envelope;
        draw_structure(renderer, envelope, &scene->state.digits[digit].outgoing, false);
        draw_structure(renderer, envelope, &scene->state.digits[digit].incoming, true);
        if (debug && scene->state.digits[digit].lifecycle != BUILDING_CLOCK_DIGIT_STABLE) {
            draw_text(renderer, envelope.x, envelope.y - 10, 1, COLOR_TEXT, lifecycle_name(scene->state.digits[digit].lifecycle));
        }
    }
    const building_clock_rect_t colon = scene->world->colon_envelope;
    fill_rect(renderer, colon.x + colon.width / 2 - 4, colon.y + colon.height / 3 - 4, 8, 8, COLOR_MASONRY);
    fill_rect(renderer, colon.x + colon.width / 2 - 4, colon.y + 2 * colon.height / 3 - 4, 8, 8, COLOR_MASONRY);
}

static void draw_falling_and_debris(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene, bool show_trajectories) {
    for (uint8_t index = 0U; index < scene->state.falling_section_count; index++) {
        const building_clock_falling_section_t* section = &scene->state.falling_sections[index];
        if (section->source_digit_id >= BUILDING_CLOCK_DIGIT_COUNT) {
            continue;
        }
        if (show_trajectories) {
            set_color(renderer, COLOR_MASONRY_DARK);
            (void)SDL_RenderDrawLine(renderer, section->start_position.x, section->start_position.y, section->landing_position.x, section->landing_position.y);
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

static void draw_temp_structures(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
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
static unsigned worker_frame(const building_clock_scene_snapshot_t* scene, const building_clock_worker_t* worker, uint8_t id) {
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

static void draw_rope_equipment(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene, uint8_t id) {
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
    (void)SDL_RenderDrawLine(renderer, ax, ay + 4, x, y - 5);
    fill_rect(renderer, x - 5, y - 5, 11, 2, COLOR_ROPE);
    fill_rect(renderer, x - 1, y - 8, 3, 5, COLOR_STEEL);
    for (uint8_t tender = 0U; tender < scene->state.worker_count; tender++) {
        if (scene->state.workers[tender].tended_builder_id == id && worker->rope.moved_vertically && scene->state.workers[tender].state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY &&
            scene->worker_presentation_positions[tender].y == ay) {
            const building_clock_point_t p = scene->worker_presentation_positions[tender];
            set_color(renderer, COLOR_ROPE);
            (void)SDL_RenderDrawLine(renderer, p.x + 7, p.y - 5, ax, ay + 2);
            fill_rect(renderer, p.x + 3, p.y - 7, 9, 6, COLOR_BOOTS);
            fill_rect(renderer, p.x + 4, p.y - 6, 7, 2, COLOR_ROPE);
            const int crank = (int)worker_frame(scene, &scene->state.workers[tender], tender);
            draw_limb(renderer, p.x + 7, p.y - 4, p.x + 7 + (crank < 4 ? 3 : -3), p.y - 4 + (crank % 4 < 2 ? -3 : 3), COLOR_LADDER);
        }
    }
}

static bool carrying_upkeep_tool(const building_clock_worker_t* worker) {
    return worker->site_activity >= BUILDING_CLOCK_UPKEEP_SWEEP && worker->site_activity <= BUILDING_CLOCK_UPKEEP_CHECK_TOOLS && worker->site_phase >= BUILDING_CLOCK_UPKEEP_APPROACH;
}

static void draw_toolbox(SDL_Renderer* renderer, int x, int y, bool open) {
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

static void draw_upkeep_stations(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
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

static uint32_t break_elapsed_ms(const building_clock_worker_t* worker) {
    /* The first ambient slot starts after the existing one-second idle delay.
     * Fit the gesture into that three-second slot instead of skipping its
     * opening motion. Later slots retain their normal four-second timing. */
    if (worker->behavior_timer_ms < 4000U)
        return worker->behavior_timer_ms < 1000U ? 0U : (worker->behavior_timer_ms - 1000U) * 4U / 3U;
    return worker->behavior_timer_ms % 4000U;
}

static break_pose_t blend_break_pose(break_pose_t from, break_pose_t to, uint32_t elapsed, uint32_t duration) {
    const int t = (int)elapsed, end = (int)duration;
    return (break_pose_t){from.hand_x + (to.hand_x - from.hand_x) * t / end, from.hand_y + (to.hand_y - from.hand_y) * t / end, from.elbow_x + (to.elbow_x - from.elbow_x) * t / end,
                          from.elbow_y + (to.elbow_y - from.elbow_y) * t / end};
}

static break_pose_t break_pose(building_clock_worker_state_kind_t state, uint32_t ms) {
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

static building_clock_point_t held_bottle_position(uint32_t ms) {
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

static building_clock_point_t tossed_bottle_position(building_clock_point_t origin, int direction, uint32_t ms) {
    /* A small over-the-shoulder throw, followed by gravity. Inputs are bounded
     * to 0..1400 ms, so all products fit signed 32-bit arithmetic. */
    const int t = (int)ms;
    return (building_clock_point_t){(int16_t)(origin.x - direction * (10 + t * 40 / 1000)), (int16_t)(origin.y - 17 + (t * t * 300 - t * 90000) / 1000000)};
}

typedef struct {
    uint16_t elapsed_ms;
    building_clock_point_t position;
    bool hit;
    uint8_t platform_id;
} bottle_landing_t;

static bottle_landing_t tossed_bottle_landing(const building_clock_world_t* world, building_clock_point_t origin, int direction) {
    bottle_landing_t landing = {.elapsed_ms = 1400U};
    for (uint8_t id = 0U; id < world->platform_count; id++) {
        const building_clock_platform_t* platform = &world->platforms[id];
        /* After the 150 ms apex the path is monotonic. At most eleven cheap
         * integer bisections per platform replace per-frame collision state.
         * Missing an edge really can land the bottle on a lower platform. */
        if (platform->surface_y < tossed_bottle_position(origin, direction, 150U).y + 3 || platform->surface_y > tossed_bottle_position(origin, direction, landing.elapsed_ms).y + 3)
            continue;
        uint32_t low = 150U, high = landing.elapsed_ms;
        while (low < high) {
            const uint32_t middle = (low + high) / 2U;
            if (tossed_bottle_position(origin, direction, middle).y + 3 < platform->surface_y)
                low = middle + 1U;
            else
                high = middle;
        }
        const building_clock_point_t point = tossed_bottle_position(origin, direction, low);
        if (point.x >= platform->x_start - 1 && point.x <= platform->x_end + 1) {
            landing = (bottle_landing_t){.elapsed_ms = (uint16_t)low, .position = {point.x, (int16_t)(platform->surface_y - 3)}, .hit = true, .platform_id = id};
        }
    }
    return landing;
}

static void draw_bottle(SDL_Renderer* renderer, int x, int y, unsigned pose, int direction) {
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

static building_clock_point_t pouring_drop_position(uint32_t elapsed_ms, unsigned drop, int direction) {
    const int t = (int)((elapsed_ms + drop * 90U) % 360U);
    return (building_clock_point_t){(int16_t)(direction * (10 - (t * 7 + 180) / 360)), (int16_t)(-14 + (t * 3 + 180) / 360)};
}

static building_clock_point_t rolling_bottle_fragment(building_clock_point_t landing, int direction, uint32_t elapsed_ms, unsigned fragment) {
    const int age = (int)elapsed_ms;
    /* Short, slowing roll in the direction of the throw. No stored particles
     * or collision updates; each fragment moves only four to eight units. */
    const int travel = (4 + (int)fragment) * age * (1500 - age) / (750 * 750);
    return (building_clock_point_t){(int16_t)(landing.x - direction * ((int)fragment * 2 - 4 + travel)), (int16_t)(landing.y + 2 - (age < 180 ? ((int)fragment + age / 60) % 2 : 0))};
}

static void draw_bottle_smash(SDL_Renderer* renderer, building_clock_point_t landing, const building_clock_platform_t* platform, int direction, uint32_t elapsed_ms) {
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

static void draw_bottle_throws(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
    for (uint8_t id = 0U; id < scene->state.worker_count; id++) {
        const building_clock_bottle_throw_t* bottle = &scene->state.bottle_throws[id];
        if (bottle->direction == 0 || scene->state.elapsed_ms < bottle->elapsed_ms || scene->state.elapsed_ms - bottle->elapsed_ms >= 1400U + 750U)
            continue;
        const uint32_t age = (uint32_t)(scene->state.elapsed_ms - bottle->elapsed_ms);
        const bottle_landing_t landing = tossed_bottle_landing(scene->world, bottle->origin, bottle->direction);
        if (age < landing.elapsed_ms) {
            const building_clock_point_t point = tossed_bottle_position(bottle->origin, bottle->direction, age);
            draw_bottle(renderer, point.x, point.y, age / 100U, bottle->direction);
        } else if (landing.hit)
            draw_bottle_smash(renderer, landing.position, &scene->world->platforms[landing.platform_id], bottle->direction, age - landing.elapsed_ms);
    }
}

static void draw_mouse_whiskers(SDL_Renderer* renderer, int x, int y, int facing, unsigned style) {
    if (style >= 4U) {
        static const SDL_Color colors[] = {{237, 229, 205, 255}, {184, 188, 201, 255}, {129, 117, 156, 255}};
        set_color(renderer, colors[style == 10U ? 2U : style >= 7U ? style - 7U : style - 4U]);
        if (style >= 7U) {
            (void)SDL_RenderDrawLine(renderer, x + facing * 2, y - 1, x + facing * (style == 10U ? 4 : 3), y - 2);
            return;
        }
        for (int whisker = -1; whisker <= 1; whisker++) {
            (void)SDL_RenderDrawLine(renderer, x - 1, y - 1 + whisker, x - 5, y - 1 + whisker * 2);
            (void)SDL_RenderDrawLine(renderer, x + 3, y - 1 + whisker, x + 7, y - 1 + whisker * 2);
        }
        return;
    }
    set_color(renderer, style == 3U ? (SDL_Color){193, 184, 190, 255} : COLOR_WORKER);
    if (style == 0U) {
        (void)SDL_RenderDrawLine(renderer, x + facing * 2, y - 1, x + facing * 4, y - 2);
        return;
    }
    const int length = style == 3U ? 3 : 5;
    (void)SDL_RenderDrawLine(renderer, x - 1, y - 1, x - length, y - 2);
    (void)SDL_RenderDrawLine(renderer, x + 2, y - 1, x + length + 1, y - 2);
    if (style == 2U) {
        (void)SDL_RenderDrawLine(renderer, x + facing * 2, y, x + facing * 5, y + 1);
    } else if (style == 3U) {
        (void)SDL_RenderDrawLine(renderer, x - 1, y + 1, x - length, y + 1);
        (void)SDL_RenderDrawLine(renderer, x + 2, y + 1, x + length + 1, y + 1);
    }
}

static void draw_mouse_whisker_variant(SDL_Renderer* renderer, const building_clock_animal_story_t* story, unsigned whiskers) {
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
    const SDL_Color fur = flashing ? (story->phase_elapsed_ms / 100U) % 2U == 0U ? (SDL_Color){252, 236, 203, 255} : (SDL_Color){226, 131, 173, 255} : (SDL_Color){163, 146, 151, 255};
    const SDL_Color pink = {225, 149, 151, 255};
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
        (void)SDL_RenderDrawLine(renderer, x + 2, tail_y + tail_direction, x + 6, tail_y + tail_direction * 3);
        (void)SDL_RenderDrawLine(renderer, x + 6, tail_y + tail_direction * 3, x + 7, tail_y + tail_direction * 6);
        return;
    }
    const int bob = moving && gait == 1U ? -1 : 0;
    const int width = 6 + size * 2, height = 3 + size * 2;
    fill_rect(renderer, x - width / 2, y - height - 1 + bob, width, height, fur);
    fill_rect(renderer, x - width / 2 + 1, y - height - 2 + bob, width - 2, 2, fur);
    const int eating = a->pose == BUILDING_CLOCK_ANIMAL_EAT ? (int)(a->pose_elapsed_ms / 120U % 2U) + 2 : 0;
    const int sniff = a->pose == BUILDING_CLOCK_ANIMAL_SNIFF ? (int)(a->pose_elapsed_ms / 160U % 2U) : 0;
    const int nose_x = x + d * (width / 2 + 2), nose_y = y - height + 1 + bob + eating + sniff;
    fill_rect(renderer, x + d * (width / 2 - 2) - 1, nose_y - 2, 4, 4, fur);
    fill_rect(renderer, x + d * 2 - 1, nose_y - 4 - size, 2 + size, 3 + size, fur);
    fill_rect(renderer, x + d * 2, nose_y - 3 - size, 1 + size, 2, pink);
    fill_rect(renderer, x - d, nose_y - 3, 2, 2, pink);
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
    (void)SDL_RenderDrawLine(renderer, x - d * width / 2, y - 2 + bob, tail, y - 1 - (int)(gait % 2U));
    (void)SDL_RenderDrawLine(renderer, tail, y - 1 - (int)(gait % 2U), tail - d * 2, y - 3);
    const int stride = airborne ? -1 : moving ? (int)gait - 1 : 0;
    fill_rect(renderer, x - 3 - stride, y - 1, 3, 1, pink);
    fill_rect(renderer, x + 2 + stride, y - 1, 3, 1, pink);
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

static void draw_mouse(SDL_Renderer* renderer, const building_clock_animal_story_t* story) {
    draw_mouse_whisker_variant(renderer, story, 10U);
}

/* Cat-local rectangles mirror about the feet, including their full width. */
static void cat_patch(SDL_Renderer* renderer, int x, int y, int facing, int left, int top, int width, int height, SDL_Color color) {
    fill_rect(renderer, x + (facing > 0 ? left : -left - width + 1), y + top, width, height, color);
}

/* Face alternatives are previewed by the host contact-sheet test. Eleven is
 * the selected C4-D face; zero retains the original for comparison. */
static void draw_cat_face_variant(SDL_Renderer* renderer, const building_clock_animal_story_t* story, unsigned face) {
    const building_clock_animal_t* a = &story->cat;
    if (!a->visible)
        return;
    const SDL_Color fur = {160, 157, 183, 255}, stripes = {90, 73, 116, 255};
    const SDL_Color cream = {231, 224, 199, 255}, pink = {211, 139, 158, 255}, eyes = {166, 222, 91, 255};
    const building_clock_point_t jump = building_clock_animal_jump_offset(a);
    const bool airborne = a->jump_elapsed_ms != 0U;
    const int x = a->position.x + jump.x, y = a->position.y + jump.y, d = a->facing;
    const unsigned frame = a->gait_units / 3U % 4U;
    const bool frightened = story->phase >= BUILDING_CLOCK_ANIMALS_STARTLED;
    const bool searching = story->phase == BUILDING_CLOCK_ANIMALS_SEARCH;
    const bool moving = airborne || a->pose == BUILDING_CLOCK_ANIMAL_WALK || a->pose == BUILDING_CLOCK_ANIMAL_RUN || a->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP;
    const bool hunting = !frightened && story->phase >= BUILDING_CLOCK_ANIMALS_CHASE_MOUSE;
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
        cat_patch(renderer, x, y, d, 4 + stride, -5, 2, 5 - (frightened ? 2 - lift : 0), fur);
        cat_patch(renderer, x, y, d, -7 - stride, -1 - lift, 3, 1, cream);
        cat_patch(renderer, x, y, d, 4 + stride, -1 - (frightened ? 2 - lift : 0), 3, 1, cream);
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
        (void)SDL_RenderDrawLine(renderer, hx + gaze * 3, hy + 1, hx + gaze * 6, hy);
        (void)SDL_RenderDrawLine(renderer, hx + gaze * 3, hy + 2, hx + gaze * 6, hy + 3);
    } else {
        /* Separate short whiskers, not a cream wedge projecting like a beak. */
        (void)SDL_RenderDrawLine(renderer, hx - gaze * 2, hy + 1, hx - gaze * 4, hy);
        (void)SDL_RenderDrawLine(renderer, hx - gaze * 2, hy + 2, hx - gaze * 4, hy + 3);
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

static void draw_cat(SDL_Renderer* renderer, const building_clock_animal_story_t* story) {
    draw_cat_face_variant(renderer, story, 11U);
}

static void draw_animals(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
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

static void draw_break_props(SDL_Renderer* renderer, const building_clock_worker_t* worker, int x, int y, int direction, break_pose_t pose) {
    const uint32_t ms = break_elapsed_ms(worker);
    if (worker->state == BUILDING_CLOCK_WORKER_SMOKE) {
        const bool inhaling = (ms >= 650U && ms < 1050U) || (ms >= 2400U && ms < 2800U);
        const int hand_x = x + direction * pose.hand_x, hand_y = y + pose.hand_y;
        fill_rect(renderer, hand_x + (direction > 0 ? 1 : -5), hand_y - 1, 5, 2, COLOR_WORKER);
        fill_rect(renderer, hand_x + (direction > 0 ? 6 : -7), hand_y - 1, 2, 2, (SDL_Color){inhaling ? 255 : 188, 49, 42, 255});
        /* Two exhalations, each breaking into three distinct, fading puffs. */
        for (uint32_t puff = 0U; puff < 6U; puff++) {
            const uint32_t released = (puff < 3U ? 1050U : 2800U) + (puff % 3U) * 150U;
            if (ms < released || ms - released >= 900U)
                continue;
            const int age = (int)(ms - released);
            const int px = x + direction * (7 + age / 140) + (int)(puff % 2U);
            const int py = y - 13 - age / 65;
            const int size = 2 + age / 300;
            const SDL_Color smoke = age < 300 ? (SDL_Color){205, 208, 220, 255} : age < 600 ? (SDL_Color){129, 139, 166, 255} : (SDL_Color){58, 65, 88, 255};
            fill_rect(renderer, px, py, size, 1, smoke);
            fill_rect(renderer, px + 1, py - 1, size - 1, 3, smoke);
            if (age > 450)
                fill_rect(renderer, px + size + 1, py - 2, 1, 1, smoke);
        }
    } else if (ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS) {
        const bool pouring = ms >= 500U && ms < 1400U;
        const building_clock_point_t bottle = held_bottle_position(ms);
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
static void draw_worker_design(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene, uint8_t worker_id, bool show_id, unsigned design) {
    static const int stride[8] = {-3, -2, 0, 2, 3, 2, 0, -2};
    static const SDL_Color uniforms[3] = {{92, 104, 191, 255}, {74, 143, 151, 255}, {139, 88, 136, 255}};
    static const SDL_Color coats[5] = {{73, 106, 166, 255}, {118, 143, 118, 255}, {77, 84, 137, 255}, {111, 137, 127, 255}, {130, 100, 153, 255}};
    static const SDL_Color hats[5] = {{230, 186, 91, 255}, {225, 221, 200, 255}, {178, 91, 92, 255}, {121, 170, 175, 255}, {139, 171, 197, 255}};
    static const SDL_Color skins[5] = {{224, 167, 128, 255}, {224, 181, 146, 255}, {213, 153, 120, 255}, {220, 180, 153, 255}, {184, 128, 103, 255}};
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    if (worker->presence == BUILDING_CLOCK_WORKER_ABSENT)
        return;
    const building_clock_job_t* job = worker->current_job_id < BUILDING_CLOCK_MAX_JOBS ? &scene->state.jobs[worker->current_job_id] : NULL;
    const unsigned frame = worker_frame(scene, worker, worker_id);
    const int x = scene->worker_presentation_positions[worker_id].x, y = scene->worker_presentation_positions[worker_id].y;
    const int direction = worker->facing == BUILDING_CLOCK_FACING_LEFT ? -1 : 1;
    const bool bottle_break = worker->state == BUILDING_CLOCK_WORKER_DRINK && worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE;
    const bool smoking = worker->state == BUILDING_CLOCK_WORKER_SMOKE;
    const uint32_t break_ms = break_elapsed_ms(worker);
    const break_pose_t break_gesture = bottle_break || smoking ? break_pose(worker->state, break_ms) : (break_pose_t){0};
    const bool head_tilt = bottle_break && break_ms >= 500U && break_ms < 1400U;
    const bool climbing = worker->state == BUILDING_CLOCK_WORKER_CLIMB;
    const bool moving = worker->state == BUILDING_CLOCK_WORKER_WALK || worker->state == BUILDING_CLOCK_WORKER_PUSH ||
                        (worker->reserved_edge_id < scene->world->navigation.edge_count && worker->state != BUILDING_CLOCK_WORKER_WAIT);
    const bool sitting = worker->state == BUILDING_CLOCK_WORKER_REST;
    const bool clearing = worker->state == BUILDING_CLOCK_WORKER_CLEAR_DEBRIS;
    const bool carrying = worker->carried_load_id < BUILDING_CLOCK_MAX_LOADS || worker->carried_debris_id < BUILDING_CLOCK_MAX_DEBRIS_PIECES;
    const bool crane_loading = job != NULL && job->kind == BUILDING_CLOCK_JOB_OPERATE_CRANE && carrying;
    const int crouch = sitting ? 5
                       : (clearing || crane_loading || (worker->site_activity == BUILDING_CLOCK_UPKEEP_TIGHTEN && worker->site_phase == BUILDING_CLOCK_UPKEEP_WORK) ||
                          (job != NULL && job->kind == BUILDING_CLOCK_JOB_STAGE_MATERIAL && worker->state == BUILDING_CLOCK_WORKER_FINISH_JOB)) &&
                               frame < 4U
                           ? 3
                           : 0;
    const int head_y = y - 16 + crouch;
    const SDL_Color uniform = design == 0U ? uniforms[worker_id % 3U] : coats[design - 1U];
    const SDL_Color helmet = design == 0U ? worker_id == 0U ? COLOR_WORKER : COLOR_LADDER : hats[design - 1U];
    const SDL_Color skin = design == 0U ? COLOR_SKIN : skins[design - 1U];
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
    const SDL_Color sleeve = design == 0U ? COLOR_WORKER : design == 1U ? (SDL_Color){171, 107, 100, 255} : design == 3U || design == 5U ? COLOR_LADDER : uniform;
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
            (void)SDL_RenderDrawLine(renderer, x + direction * 3, head_y - 1, x + direction * 6, head_y - 3);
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
    draw_limb(renderer, x - 1, y - 5 + crouch, x - leg - (sitting ? 3 : 0), y + foot_y, uniform);
    draw_limb(renderer, x + 1, y - 5 + crouch, x + leg + (sitting ? 3 : 0), y + (climbing ? -3 - foot_y : 0), uniform);
    fill_rect(renderer, x - leg - 1 - (sitting ? 3 : 0), y + foot_y, 4, 2, COLOR_BOOTS);
    fill_rect(renderer, x + leg - 1 + (sitting ? 3 : 0), y + (climbing ? -3 - foot_y : 0), 4, 2, COLOR_BOOTS);
    int left_x = x - 5, left_y = y - 6 + crouch, right_x = x + 5, right_y = y - 6 + crouch;
    if (climbing) {
        left_y = y - (frame < 4U ? 14 : 7);
        right_y = y - (frame < 4U ? 7 : 14);
    } else if (worker->site_activity != BUILDING_CLOCK_UPKEEP_NONE && worker->site_phase == BUILDING_CLOCK_UPKEEP_WORK && worker->state != BUILDING_CLOCK_WORKER_WATCH) {
        if (worker->site_activity == BUILDING_CLOCK_UPKEEP_SWEEP) {
            const int brush_x = x + direction * (frame < 4U ? 7 : 12);
            left_x = x + direction * 3;
            left_y = y - 10;
            right_x = x + direction * 6;
            right_y = y - 6;
            draw_limb(renderer, left_x, left_y - 2, brush_x, y - 1, COLOR_ROPE);
            fill_rect(renderer, brush_x - 4, y - 1, 8, 2, COLOR_BOOTS);
            if (frame >= 4U) {
                fill_rect(renderer, brush_x + direction * 5, y - 2, 2, 1, COLOR_ROPE);
                fill_rect(renderer, brush_x + direction * 8, y - 3, 1, 1, COLOR_BOOTS);
            }
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_TIGHTEN) {
            /* Kneel to a real beam joint; no hammering imaginary head-height air. */
            right_x = x + direction * (frame < 4U ? 6 : 9);
            right_y = y - 1;
            left_x = x + direction * 4;
            left_y = y - 3;
            draw_limb(renderer, right_x, right_y, right_x + direction * 3, right_y + 3, COLOR_STEEL);
            fill_rect(renderer, right_x + direction * 3 - 1, y + 2, 3, 2, COLOR_WORKER);
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_PLAN) {
            const uint8_t partner_id = worker->site_partner_id;
            if (partner_id < scene->state.worker_count && scene->state.workers[partner_id].site_phase == BUILDING_CLOCK_UPKEEP_WORK) {
                const building_clock_worker_t* partner = &scene->state.workers[partner_id];
                /* A shared folded drawing is passed hand to hand, never thrown.
                 * Only one copy is drawn; both workers reach towards it. */
                const uint16_t together_ms = worker->site_elapsed_ms < partner->site_elapsed_ms ? worker->site_elapsed_ms : partner->site_elapsed_ms;
                left_x = x + direction * 7;
                right_x = x + direction * (frame < 4U ? 10 : 8);
                left_y = right_y = y - 8;
                if (worker_id < partner_id) {
                    int handoff = together_ms < 1500U ? 0 : together_ms > 2500U ? 1000 : (int)together_ms - 1500;
                    const int paper_x = (x + partner->position.x) / 2 + direction * (-4 + handoff * 8 / 1000);
                    fill_rect(renderer, paper_x - 4, y - 10, 9, 6, COLOR_WORKER);
                    fill_rect(renderer, paper_x - 2, y - 9, 1, 4, COLOR_STEEL);
                    fill_rect(renderer, paper_x, y - 8, 3, 1, COLOR_STEEL_DARK);
                    fill_rect(renderer, right_x, right_y - (frame < 4U ? 2 : 0), 3, 1, COLOR_ROPE);
                }
            }
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_TEA) {
            right_x = x + direction * 5;
            right_y = frame < 4U ? head_y + 6 : y - 6;
            fill_rect(renderer, right_x - 1, right_y - 3, 4, 4, COLOR_WORKER);
            if (worker->site_elapsed_ms < 750U) {
                /* Pour from the real flask at the meeting's bench. */
                fill_rect(renderer, right_x + direction * 3, right_y - 5, 5, 3, COLOR_STEEL);
                fill_rect(renderer, right_x + direction * 2, right_y - 2, 1, 3, COLOR_ROPE);
            }
        } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_SURVEY) {
            left_x = x + direction * 5;
            left_y = y - 8;
            right_x = x + direction * (frame < 4U ? 7 : 10);
            right_y = y - (frame < 4U ? 8 : 2);
            fill_rect(renderer, left_x - 2, left_y - 2, 5, 7, COLOR_BOOTS);
            fill_rect(renderer, left_x - 1, left_y - 1, 3, 5, COLOR_WORKER);
            fill_rect(renderer, right_x, right_y - 1, 2, 1, COLOR_WORKER);
        } else {
            left_x = x + direction * 5;
            right_x = x + direction * (frame < 4U ? 8 : 5);
            left_y = right_y = y - 5;
            draw_toolbox(renderer, x + direction * 8, y - 1, true);
            fill_rect(renderer, right_x, right_y - 3, 1, 4, COLOR_STEEL);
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
            right_x = frame < 4U ? x + direction * 5 : target_x;
            right_y = frame < 4U ? y - 17 : target_y;
            left_x = target_x;
            left_y = target_y + 2;
            draw_limb(renderer, right_x, right_y, right_x + direction * 2, right_y - 4, COLOR_BOOTS);
            fill_rect(renderer, right_x + direction * 2 - 2, right_y - 6, 6, 3, COLOR_STEEL);
            if (frame == 4U) {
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
    } else if (worker->state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY && worker->tended_builder_id < scene->state.worker_count &&
               scene->state.workers[worker->tended_builder_id].rope.moved_vertically) {
        fill_rect(renderer, x + 3, y - 7, 9, 6, COLOR_BOOTS);
        fill_rect(renderer, x + 4, y - 6, 7, 2, COLOR_ROPE);
        draw_limb(renderer, x + 7, y - 4, x + 7 + (frame < 4U ? 3 : -3), y - 4 + (frame % 4U < 2U ? -3 : 3), COLOR_LADDER);
        right_x = x + 7 + (frame < 4U ? 3 : -3);
        right_y = y - 4 + (frame % 4U < 2U ? -3 : 3);
    } else if (clearing) {
        right_x = x + direction * (frame < 4U ? 4 : 8);
        right_y = y - 5;
        draw_limb(renderer, right_x, right_y, x + direction * 12, y, COLOR_BOOTS);
        fill_rect(renderer, x + direction * 10, y - 1, 6, 3, COLOR_STEEL);
        if (frame >= 4U) {
            fill_rect(renderer, x + direction * 10, y - (int)(frame - 3U), 3, 2, COLOR_MASONRY);
            fill_rect(renderer, x + direction * 13, y - 2, 2, 1, COLOR_MASONRY_DARK);
        }
    } else if (worker->state == BUILDING_CLOCK_WORKER_INSPECT) {
        left_x = x + direction * 5;
        left_y = y - 8;
        right_x = x + direction * (frame < 4U ? 8 : 5);
        right_y = y - (frame < 4U ? 10 : 7);
        fill_rect(renderer, left_x - 2, left_y - 2, 5, 7, COLOR_BOOTS);
        fill_rect(renderer, left_x - 1, left_y - 1, 3, 4, COLOR_WORKER);
    } else if (worker->state == BUILDING_CLOCK_WORKER_CELEBRATE) {
        left_x = x - 6;
        right_x = x + 6;
        left_y = y - 16 - (int)(frame % 3U);
        right_y = y - 18 + (int)(frame % 3U);
    } else if (bottle_break || smoking) {
        right_x = x + direction * break_gesture.hand_x;
        right_y = y + break_gesture.hand_y;
    } else if (sitting) {
        fill_rect(renderer, x - 5, y - 3, 11, 3, COLOR_BOOTS);
        right_x = x + 4;
        right_y = y - 2;
    } else if (worker->state == BUILDING_CLOCK_WORKER_WAIT || worker->state == BUILDING_CLOCK_WORKER_WATCH || worker->state == BUILDING_CLOCK_WORKER_AVOID_DANGER) {
        right_x = x + direction * 5;
        right_y = frame < 4U ? head_y + 2 : y - 6;
        if (worker->state == BUILDING_CLOCK_WORKER_WAIT && frame == 0U) {
            /* A boot tap and a look towards the blocked route, not a UI icon. */
            fill_rect(renderer, x + direction * 4, y - 1, 3, 2, COLOR_BOOTS);
        }
    } else if (worker->state == BUILDING_CLOCK_WORKER_PUSH) {
        left_x = x + direction * 8;
        right_x = x + direction * 10;
        left_y = right_y = y - 7;
    } else if (carrying_upkeep_tool(worker)) {
        right_x = x + direction * 7;
        right_y = y - 5 + (moving ? (int)(frame % 2U) : 0);
        draw_toolbox(renderer, right_x, right_y + 4, worker->site_activity == BUILDING_CLOCK_UPKEEP_CHECK_TOOLS && !moving);
    } else if (carrying || worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_TRANSFER || (job != NULL && job->kind == BUILDING_CLOCK_JOB_STAGE_MATERIAL)) {
        right_x = x + direction * 6;
        right_y = y - 6 + (int)(frame % 3U);
        left_x = x - direction * 4;
        left_y = y - 6;
    } else if (moving) {
        left_x -= stride[frame];
        right_x += stride[frame];
    }
    if (worker->passing_side != 0 && !carrying) {
        /* Turn a shoulder and acknowledge the colleague instead of two full
         * frontal silhouettes passing indistinguishably through each other. */
        left_x = x - direction * 2;
        left_y = y - 7;
        right_x = x + direction * 3;
        right_y = head_y + 2;
    }
    if (scene->state.animals.phase == BUILDING_CLOCK_ANIMALS_DROP && worker_id == scene->state.animals.dropper_worker_id && scene->state.animals.phase_elapsed_ms < 450U &&
        abs(x - scene->state.animals.drop_origin.x) < 12) {
        const int drop_direction = scene->state.animals.drop_origin.x < worker->position.x ? -1 : 1;
        right_x = x + drop_direction * 6;
        right_y = y - 5;
    }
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
    if (bottle_break || smoking)
        draw_break_props(renderer, worker, x, y, direction, break_gesture);
    if (carrying && !climbing) {
        fill_rect(renderer, x - 5, y - 5, 11, 2, COLOR_ROPE);
        fill_rect(renderer, x - 5, y - 9, 1, 4, COLOR_ROPE);
        fill_rect(renderer, x + 5, y - 9, 1, 4, COLOR_ROPE);
    }
    if (worker->carried_debris_id < BUILDING_CLOCK_MAX_DEBRIS_PIECES) {
        int sx = x + direction * 7, sy = y - 6;
        if (job != NULL && job->kind == BUILDING_CLOCK_JOB_CLEAR_DEBRIS && worker->state == BUILDING_CLOCK_WORKER_FINISH_JOB) {
            const building_clock_debris_t* debris = &scene->state.debris[worker->carried_debris_id];
            const building_clock_rect_t bay = scene->world->debris_bays[debris->debris_bay_id].area;
            const int progress = (int)(worker->state_elapsed_ms * 1000U / job->action_duration_ms);
            sx += ((bay.x + (int)bay.width / 2) - sx) * progress / 1000;
            sy += (bay.y + 8 - sy) * progress * progress / 1000000;
        }
        draw_recovery_sack(renderer, sx, sy);
    }
    if (show_id) {
        char label[4];
        (void)snprintf(label, sizeof(label), "%u", worker_id);
        draw_text(renderer, x + 7, y - 20, 1, COLOR_WORKER, label);
    }
}

static void draw_worker(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene, uint8_t worker_id, bool show_id) {
    /* Stable IDs keep each worker's appearance through job changes/replay.
     * Even IDs wear hard hats; odd IDs wear flat caps. No stored appearance. */
    draw_worker_design(renderer, scene, worker_id, show_id, (worker_id + scene->state.workers[worker_id].incarnation) % 2U == 0U ? 0U : 3U);
}

static void draw_navigation(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene, const viewer_overlays_t* overlays) {
    const building_clock_nav_graph_t* graph = &scene->world->navigation;
    if (overlays->navigation) {
        for (uint16_t edge = 0U; edge < graph->edge_count; edge++) {
            const building_clock_nav_edge_t* item = &graph->edges[edge];
            SDL_Color color = scene->navigation.edge_owner_masks[edge] != 0U ? COLOR_HAZARD : COLOR_STEEL_DARK;
            if (item->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB) {
                color = COLOR_LADDER;
            }
            set_color(renderer, color);
            (void)SDL_RenderDrawLine(renderer, graph->nodes[item->from_node_id].position.x, graph->nodes[item->from_node_id].position.y, graph->nodes[item->to_node_id].position.x,
                                     graph->nodes[item->to_node_id].position.y);
        }
        for (uint8_t node = 0U; node < graph->node_count; node++) {
            const building_clock_point_t position = graph->nodes[node].position;
            const SDL_Color color = scene->navigation.node_owner_masks[node] != 0U ? COLOR_HAZARD : COLOR_DEBUG;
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
                (void)SDL_RenderDrawLine(renderer, from.x, from.y - 2, to.x, to.y - 2);
            }
        }
    }
}

static void draw_debug_areas(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene, const viewer_overlays_t* overlays) {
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

static void draw_status(SDL_Renderer* renderer, const viewer_t* viewer) {
    char line[160];
    fill_rect(renderer, 0, 0, BUILDING_CLOCK_WORLD_WIDTH, 25, (SDL_Color){10, 12, 20, 255});
    (void)snprintf(line, sizeof(line), "SEED %016" PRIx64 "  V%" PRIu32 " A%u  %s  N%u E%u", viewer->world.replay.root_seed, viewer->world.replay.generator_version,
                   viewer->world.replay.generation_attempt, topology_name(viewer->world.topology_family), viewer->world.navigation.node_count, viewer->world.navigation.edge_count);
    draw_text(renderer, 4, 3, 1, COLOR_TEXT, line);
    (void)snprintf(line, sizeof(line), "%02u:%02u > %02u:%02u  %s  WAIT %" PRIu32 " CONFLICT %" PRIu32, viewer->scene.state.current_hour, viewer->scene.state.current_minute,
                   viewer->scene.state.target_hour, viewer->scene.state.target_minute, viewer->paused ? "PAUSED" : "RUN", viewer->scene.metrics.wait_events,
                   viewer->scene.metrics.reservation_conflicts);
    draw_text(renderer, 4, 13, 1, COLOR_TEXT, line);
}

static void draw_date(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
    static const char* const weekdays[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const char* const months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    char text[40];
    fill_rect(renderer, 0, scene->world->date_band.y, BUILDING_CLOCK_WORLD_WIDTH, scene->world->date_band.height, (SDL_Color){9, 11, 17, 255});
    (void)snprintf(text, sizeof(text), "%s %02u %s %04u", weekdays[scene->state.date.weekday % 7U], scene->state.date.day,
                   months[scene->state.date.month > 0U && scene->state.date.month <= 12U ? scene->state.date.month - 1U : 0U], scene->state.date.year);
    int x = 115;
    for (const char* character = text; *character != '\0'; character++) {
        const char glyph[] = {*character, '\0'};
        const SDL_Color color = *character >= '0' && *character <= '9' ? COLOR_STEEL : COLOR_MASONRY_LIGHT;
        draw_text(renderer, x, scene->world->date_band.y + 23, 3, color, glyph);
        x += 6 * 3;
    }
}

static void draw_site_feedback(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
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

static void draw_demon_tail(SDL_Renderer* renderer, uint32_t age, int x, int y, SDL_Color red) {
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

static void draw_demon(SDL_Renderer* renderer, uint32_t age, int x, int y) {
    const SDL_Color red = {229, 36, 51, 255}, shade = {139, 29, 49, 255};
    const SDL_Color horn = {244, 213, 157, 255}, eye = {248, 231, 111, 255};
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

static void draw_accident(SDL_Renderer* renderer, const building_clock_scene_snapshot_t* scene) {
    const building_clock_accident_t* a = &scene->state.accident;
    if (a->phase != BUILDING_CLOCK_ACCIDENT_AFTERMATH)
        return;
    const uint32_t age = a->elapsed_ms - a->impact_ms;
    const SDL_Color red = {229, 36, 51, 255};
    for (unsigned id = 0U; id < BUILDING_CLOCK_ACCIDENT_PARTICLES; id++) {
        building_clock_point_t p;
        if (building_clock_accident_particle(a, id, age, &p)) {
            const int size = id % 4U == 0U ? 1 : 2;
            fill_rect(renderer, p.x, p.y - size, size, size, id % 3U == 0U ? (SDL_Color){255, 73, 63, 255} : red);
        }
    }
    building_clock_point_t p;
    if (age < 100U)
        fill_rect(renderer, a->impact.x - 3, a->impact.y - 2, 7, 2, red);
    if (!building_clock_accident_departure(a, age, &p))
        return;
    const int x = p.x, y = p.y;
    if (!a->heaven) {
        draw_demon(renderer, age, x, y);
        return;
    }
    const unsigned frame = age / 120U % 6U;
    const SDL_Color body = {255, 253, 240, 255};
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

static void render_scene(SDL_Renderer* renderer, viewer_t* viewer) {
    if (building_clock_scene_capture(&viewer->world, &viewer->simulation, &viewer->scene) != BUILDING_CLOCK_SCENE_OK) {
        return;
    }
    set_color(renderer, COLOR_BACKGROUND);
    (void)SDL_RenderClear(renderer);
    draw_locations(renderer, viewer->scene.world, viewer->overlays.locations);
    draw_platforms(renderer, viewer->scene.world);
    draw_ladders(renderer, viewer->scene.world);
    draw_machinery(renderer, &viewer->scene);
    draw_navigation(renderer, &viewer->scene, &viewer->overlays);
    draw_digits(renderer, &viewer->scene, viewer->overlays.status);
    draw_temp_structures(renderer, &viewer->scene);
    draw_falling_and_debris(renderer, &viewer->scene, viewer->overlays.hazards);
    draw_loads(renderer, &viewer->scene);
    draw_upkeep_stations(renderer, &viewer->scene);
    draw_site_feedback(renderer, &viewer->scene);
    draw_debug_areas(renderer, &viewer->scene, &viewer->overlays);
    for (int lane = -1; lane <= 1; lane++) {
        for (uint8_t worker = 0U; worker < viewer->scene.state.worker_count; worker++) {
            if (viewer->scene.state.workers[worker].passing_side == lane) {
                draw_worker(renderer, &viewer->scene, worker, viewer->overlays.navigation || viewer->overlays.worker_routes);
            }
        }
    }
    draw_bottle_throws(renderer, &viewer->scene);
    draw_accident(renderer, &viewer->scene);
    draw_animals(renderer, &viewer->scene);
    draw_date(renderer, &viewer->scene);
    if (viewer->overlays.status) {
        draw_status(renderer, viewer);
    }
    SDL_RenderPresent(renderer);
}

static void refresh_demo_jobs(viewer_t* viewer) {
    if (building_clock_simulation_transition_active(&viewer->simulation)) {
        return;
    }
    for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
        const building_clock_job_status_t status = viewer->simulation.state.jobs[job].status;
        if (status == BUILDING_CLOCK_JOB_COMPLETE || status == BUILDING_CLOCK_JOB_CANCELLED) {
            (void)building_clock_simulation_recycle_job(&viewer->simulation, job);
        }
    }
}

static void scenario_times(viewer_scenario_t scenario, uint8_t* from_hour, uint8_t* from_minute, uint8_t* to_hour, uint8_t* to_minute) {
    *from_hour = 14U;
    *from_minute = 37U;
    *to_hour = 14U;
    *to_minute = 38U;
    if (scenario == SCENARIO_ROLLOVER) {
        *from_hour = 14U;
        *from_minute = 59U;
        *to_hour = 15U;
        *to_minute = 0U;
    } else if (scenario == SCENARIO_MIDNIGHT) {
        *from_hour = 23U;
        *from_minute = 59U;
        *to_hour = 0U;
        *to_minute = 0U;
    }
}

/* Dedicated accident fixtures start a free worker on a real elevated node.
 * This is initial test setup, not runtime teleportation or a death shortcut. */
static bool start_accident_fixture(viewer_t* viewer) {
    building_clock_worker_t* w = &viewer->simulation.state.workers[0];
    for (uint8_t node = 0U; node < viewer->world.navigation.node_count; node++) {
        const building_clock_point_t point = viewer->world.navigation.nodes[node].position;
        bool on_platform = false;
        for (uint8_t platform = 0U; platform < viewer->world.platform_count; platform++) {
            const building_clock_platform_t* p = &viewer->world.platforms[platform];
            on_platform |= point.y == p->surface_y && point.x >= p->x_start && point.x <= p->x_end;
        }
        if (!on_platform)
            continue;
        building_clock_navigation_release_owner(&viewer->simulation.navigation, 0U);
        w->position = viewer->world.navigation.nodes[node].position;
        w->current_node_id = node;
        if (building_clock_accidents_trigger(&viewer->simulation, &viewer->world, viewer->afterlife))
            return true;
    }
    return false;
}

static bool host_offset(time_t utc, int32_t* offset) {
    const struct tm* local = localtime(&utc);
    if (local == NULL)
        return false;
    const building_clock_local_time_t civil = {
        .date = {.year = (uint16_t)(local->tm_year + 1900), .month = (uint8_t)(local->tm_mon + 1), .day = (uint8_t)local->tm_mday},
        .hour = (uint8_t)local->tm_hour,
        .minute = (uint8_t)local->tm_min,
        .second = (uint8_t)local->tm_sec,
    };
    int64_t epoch;
    if (!building_clock_epoch_ms(&civil, 0, &epoch))
        return false;
    *offset = (int32_t)(epoch / 1000 - (int64_t)utc);
    return true;
}

static bool sample_live_clock(viewer_t* viewer, bool force) {
    struct timespec sample;
    int32_t offset;
    if (timespec_get(&sample, TIME_UTC) != TIME_UTC || !host_offset(sample.tv_sec, &offset))
        return false;
    const int64_t epoch = (int64_t)sample.tv_sec * 1000 + sample.tv_nsec / 1000000;
    const int64_t difference = epoch - viewer->clock.utc_ms;
    if (force || difference > 1000 || difference < -1000 || offset != viewer->clock.utc_offset_seconds) {
        if (building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, epoch, offset) != BUILDING_CLOCK_SIMULATION_OK)
            return false;
    }
    const int64_t boundary = (viewer->clock.utc_ms / 60000 + 1) * 60000;
    int32_t next_offset;
    if (host_offset((time_t)(boundary / 1000), &next_offset) && next_offset != viewer->clock.utc_offset_seconds)
        (void)building_clock_clock_schedule_offset(&viewer->clock, boundary, next_offset);
    return true;
}

static bool reset_viewer(viewer_t* viewer, bool select_world) {
    if (select_world) {
        viewer->selection = building_clock_select_world(&viewer->world, viewer->root_seed, viewer->generator_version);
        if (viewer->selection.status != BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED && viewer->selection.status != BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK) {
            fprintf(stderr, "World selection failed: %s\n", building_clock_world_selection_status_name(viewer->selection.status));
            return false;
        }
    }
    if (building_clock_simulation_init(&viewer->simulation, &viewer->world, 6U) != BUILDING_CLOCK_SIMULATION_OK) {
        return false;
    }
    viewer->simulation.crane_enabled = !viewer->manual_crane;
    viewer->simulation.animals_enabled = !viewer->no_animals;
    if (viewer->no_accidents)
        viewer->simulation.accident_interval_ms = 0U;
    viewer->interrupt_done = false;
    uint8_t from_hour;
    uint8_t from_minute;
    uint8_t to_hour;
    uint8_t to_minute;
    scenario_times(viewer->scenario, &from_hour, &from_minute, &to_hour, &to_minute);
    if (!viewer->live_clock && !viewer->has_clock_start && building_clock_simulation_set_time(&viewer->simulation, &viewer->world, from_hour, from_minute) != BUILDING_CLOCK_SIMULATION_OK) {
        return false;
    }
    viewer->simulation.state.date = (building_clock_date_t){.year = 1984U, .month = 10U, .day = 26U, .weekday = 5U};
    viewer->next_job_refresh_ms = viewer->scenario == SCENARIO_STABLE ? 5000U : 1000U;
    memset(&viewer->clock, 0, sizeof(viewer->clock));
    if (viewer->scenario == SCENARIO_UNFINISHED) {
        const building_clock_local_time_t initial =
            viewer->has_clock_start ? viewer->clock_start : (building_clock_local_time_t){.date = viewer->simulation.state.date, .hour = from_hour, .minute = from_minute};
        int64_t epoch;
        if (viewer->live_clock) {
            if (!sample_live_clock(viewer, true))
                return false;
        } else if (!building_clock_epoch_ms(&initial, 0, &epoch) || building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, epoch, 0) != BUILDING_CLOCK_SIMULATION_OK) {
            return false;
        }
        viewer->clock.preparation_enabled = !viewer->no_preparation;
    }
    if (viewer->scenario != SCENARIO_STABLE && viewer->scenario != SCENARIO_ANIMALS && viewer->scenario != SCENARIO_ACCIDENT && viewer->scenario != SCENARIO_UNFINISHED &&
        building_clock_simulation_set_time(&viewer->simulation, &viewer->world, to_hour, to_minute) != BUILDING_CLOCK_SIMULATION_OK) {
        return false;
    }
    if ((viewer->force_animals || viewer->scenario == SCENARIO_ANIMALS) && !building_clock_animals_trigger(&viewer->simulation, &viewer->world)) {
        fprintf(stderr, "Cannot start cat-and-mouse story in this world/state\n");
        return false;
    }
    if (viewer->scenario == SCENARIO_ACCIDENT && !start_accident_fixture(viewer)) {
        fprintf(stderr, "No safe accident fixture in this world\n");
        return false;
    }
    printf("World seed=%016" PRIx64 " version=%" PRIu32 " attempt=%u topology=%s nodes=%u edges=%u%s\n", viewer->world.replay.root_seed, viewer->world.replay.generator_version,
           viewer->world.replay.generation_attempt, topology_name(viewer->world.topology_family), viewer->world.navigation.node_count, viewer->world.navigation.edge_count,
           viewer->selection.fallback_used ? " fallback" : "");
    if (viewer->scenario == SCENARIO_UNFINISHED) {
        building_clock_local_time_t now;
        if (building_clock_local_time(viewer->clock.utc_ms, viewer->clock.utc_offset_seconds, &now))
            printf("Clock: %s %04u-%02u-%02u %02u:%02u:%02u offset=%d seconds, advance preparation %s\n", viewer->live_clock ? "live" : "demo", now.date.year, now.date.month, now.date.day, now.hour,
                   now.minute, now.second, viewer->clock.utc_offset_seconds, viewer->clock.preparation_enabled ? "on" : "off");
    }
    return true;
}

static void advance_viewer(viewer_t* viewer, uint32_t elapsed_ms) {
    if (viewer->live_clock && !sample_live_clock(viewer, false)) {
        fprintf(stderr, "Cannot sample live clock\n");
        return;
    }
    uint32_t remaining = elapsed_ms;
    while (remaining > 0U) {
        uint32_t delta = remaining > BUILDING_CLOCK_SIMULATION_MAX_STEP_MS ? BUILDING_CLOCK_SIMULATION_MAX_STEP_MS : remaining;
        if (!viewer->interrupt_done && viewer->interrupt_at_ms > viewer->simulation.state.elapsed_ms && viewer->interrupt_at_ms - viewer->simulation.state.elapsed_ms < delta) {
            delta = (uint32_t)(viewer->interrupt_at_ms - viewer->simulation.state.elapsed_ms);
        }
        const uint8_t accident_phase = viewer->simulation.state.accident.phase;
        const uint32_t replacements = viewer->simulation.state.accident.replacements;
        const building_clock_simulation_step_result_t result = viewer->scenario == SCENARIO_UNFINISHED ? building_clock_clock_step(&viewer->clock, &viewer->simulation, &viewer->world, delta)
                                                                                                       : building_clock_simulation_step(&viewer->simulation, &viewer->world, delta);
        if (viewer->scenario == SCENARIO_ACCIDENT && (accident_phase != viewer->simulation.state.accident.phase || replacements != viewer->simulation.state.accident.replacements)) {
            const building_clock_accident_t* a = &viewer->simulation.state.accident;
            printf("Accident: ms=%u phase=%u worker=%u at=%d,%d impact=%d,%d impact-ms=%u fall-ms=%u fate=%s replacements=%u\n", a->elapsed_ms, a->phase, a->worker_id,
                   viewer->simulation.state.workers[a->worker_id].position.x, viewer->simulation.state.workers[a->worker_id].position.y, a->impact.x, a->impact.y, a->impact_ms, a->fall_ms,
                   a->heaven ? "heaven" : "hell", a->replacements);
        }
        if (result.processed_ms == 0U) {
            break;
        }
        remaining -= result.processed_ms;
        const bool interrupt = viewer->interrupt_at_ms > 0U && !viewer->interrupt_done && viewer->simulation.state.elapsed_ms >= viewer->interrupt_at_ms;
        if (interrupt) {
            const uint16_t minutes = (uint16_t)(((uint16_t)viewer->simulation.state.target_hour * 60U + viewer->simulation.state.target_minute + 1U) % 1440U);
            if (viewer->scenario == SCENARIO_UNFINISHED)
                (void)building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, viewer->clock.utc_ms + 60000, viewer->clock.utc_offset_seconds);
            else
                (void)building_clock_simulation_set_time(&viewer->simulation, &viewer->world, (uint8_t)(minutes / 60U), (uint8_t)(minutes % 60U));
            viewer->interrupt_done = viewer->interrupt_done || interrupt;
        }
        if (viewer->simulation.state.elapsed_ms >= viewer->next_job_refresh_ms) {
            refresh_demo_jobs(viewer);
            viewer->next_job_refresh_ms = viewer->simulation.state.elapsed_ms + 1000U;
        }
    }
}

static bool save_png(SDL_Surface* surface, const char* path) {
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0U);
    if (rgba == NULL) {
        return false;
    }
    FILE* file = fopen(path, "wb");
    if (file == NULL) {
        SDL_FreeSurface(rgba);
        return false;
    }
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png == NULL ? NULL : png_create_info_struct(png);
    if (png == NULL || info == NULL) {
        png_destroy_write_struct(&png, &info);
        (void)fclose(file);
        SDL_FreeSurface(rgba);
        return false;
    }
    if (setjmp(png_jmpbuf(png)) != 0) {
        png_destroy_write_struct(&png, &info);
        (void)fclose(file);
        SDL_FreeSurface(rgba);
        return false;
    }

    png_init_io(png, file);
    png_set_IHDR(png, info, (png_uint_32)rgba->w, (png_uint_32)rgba->h, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    for (int y = 0; y < rgba->h; y++) {
        png_write_row(png, (png_bytep)((uint8_t*)rgba->pixels + y * rgba->pitch));
    }
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    (void)fclose(file);
    SDL_FreeSurface(rgba);
    return true;
}

static bool path_is_png(const char* path) {
    const char* extension = strrchr(path, '.');
    return extension != NULL && strcmp(extension, ".png") == 0;
}

static void save_screenshot(SDL_Surface* surface, const char* path) {
    const bool saved = path_is_png(path) ? save_png(surface, path) : SDL_SaveBMP(surface, path) == 0;
    if (saved) {
        printf("Saved %s\n", path);
    } else {
        fprintf(stderr, "Unable to save %s\n", path);
    }
}

static void save_interactive_screenshot(SDL_Surface* surface) {
    char path[64];
    const time_t now = time(NULL);
    const struct tm* local = localtime(&now);
    if (local == NULL || strftime(path, sizeof(path), "building_clock_%Y%m%d_%H%M%S.png", local) == 0U) {
        (void)snprintf(path, sizeof(path), "building_clock.png");
    }
    save_screenshot(surface, path);
}

static void print_controls(void) {
    puts("Controls: SPACE pause | . / RIGHT step 50ms | R replay (demo) / resample (live) | N next seed");
    puts("          0 stable | 1 14:37->14:38 | 2 14:59->15:00 | 3 23:59->00:00");
    puts("          4 continuous: advance minute every 60 simulated seconds, even if unfinished | M next minute now");
    puts("          Continuous mode prepares from second 40; demolition waits for the minute boundary");
    puts("          C restart cat-and-mouse story now (no worker resources reserved)");
    puts("          A request a safe off-duty worker accident (refused during construction)");
    puts("          TAB status | V navigation | I node IDs | L locations | H hazards | W worker routes | D digit areas");
    puts("          S timestamped PNG screenshot | + / = / - speed (1x-8x) | ESC quit");
}

static void print_help(const char* program) {
    printf("Usage: %s [options]\n", program);
    puts("  --help, -h                 Show options and interactive controls; exit");
    puts("  --seed N                   Fixed root seed (decimal or 0x hexadecimal)");
    puts("  --scenario NAME            stable, single (default), rollover, midnight, continuous, animals, accident");
    puts("                             unfinished is an alias for continuous (keyboard 4)");
    puts("  --afterlife NAME           auto (default), heaven or hell for accident tests");
    puts("  --no-accidents             Disable automatic accidents (test trigger still works)");
    puts("  --no-crane                 Disable new crane dispatch for manual-only comparison");
    puts("  --live-clock               Continuous mode using host UTC and local calendar/timezone (not deterministic)");
    puts("  --clock-start DATE          Continuous demo start, e.g. 2026-12-31T23:59:35 (UTC)");
    puts("  --no-preparation            Continuous-mode A/B: disable minute-ahead staging/evacuation");
    puts("  --cat-mouse                Trigger one story immediately in any scenario/replay");
    puts("  --no-animals               Disable automatic incidental stories for comparisons");
    puts("  --animal-check             Render and check one complete cat-and-mouse story");
    puts("  --interrupt-at-ms N         Advance target once at N ms (multiple of 50)");
    puts("  --duration-ms N             Screenshot time or sequence duration in simulated ms");
    puts("  --screenshot FILE           Save a headless capture; .png selects PNG, otherwise BMP");
    puts("  --sequence DIR              Save numbered PNG frames to an existing directory");
    puts("  --sequence-start-ms N       Advance without rendering before capture (multiple of 50)");
    puts("                             animals sequences default to a complete story (240 s cap)");
    puts("                             accident sequences default to 22 simulated seconds");
    puts("  --frame-ms N                Sequence interval (default 100; positive multiple of 50)");
    puts("  --all-overlays              Start with all debug overlays enabled");
    puts("  --animation-check           Run character animation checks and exit");
    puts("  --animation-sheet PNG       Save animation sheet and run the checks");
    puts("  --diagnose N                Report generation/selection statistics for N roots");
    puts("");
    print_controls();
}

static void handle_key(viewer_t* viewer, SDL_Surface* surface, SDL_Keycode key) {
    switch (key) {
    case SDLK_TAB:
        viewer->overlays.status = !viewer->overlays.status;
        break;
    case SDLK_ESCAPE:
        viewer->running = false;
        break;
    case SDLK_SPACE:
        viewer->paused = !viewer->paused;
        break;
    case SDLK_PERIOD:
    case SDLK_RIGHT:
        advance_viewer(viewer, VIEW_STEP_MS);
        break;
    case SDLK_r:
        (void)reset_viewer(viewer, false);
        break;
    case SDLK_c:
        building_clock_animals_cancel(&viewer->simulation);
        if (!building_clock_animals_trigger(&viewer->simulation, &viewer->world))
            puts("Cat-and-mouse could not start: no free-handed worker on a suitable platform yet");
        break;
    case SDLK_a:
        if (!building_clock_accidents_trigger(&viewer->simulation, &viewer->world, viewer->afterlife))
            puts("No safe accident opportunity: worker busy, no clear fall, or story already active");
        break;
    case SDLK_n:
        viewer->root_seed += NEXT_SEED_DELTA;
        (void)reset_viewer(viewer, true);
        break;
    case SDLK_0:
    case SDLK_1:
    case SDLK_2:
    case SDLK_3:
    case SDLK_4:
        viewer->live_clock = false;
        viewer->has_clock_start = false;
        viewer->scenario = key == SDLK_4 ? SCENARIO_UNFINISHED : (key == SDLK_0 ? SCENARIO_STABLE : (key == SDLK_1 ? SCENARIO_SINGLE : (key == SDLK_2 ? SCENARIO_ROLLOVER : SCENARIO_MIDNIGHT)));
        (void)reset_viewer(viewer, false);
        break;
    case SDLK_v:
        viewer->overlays.navigation = !viewer->overlays.navigation;
        break;
    case SDLK_m: {
        const uint16_t minutes = (uint16_t)(((uint16_t)viewer->simulation.state.target_hour * 60U + viewer->simulation.state.target_minute + 1U) % 1440U);
        if (viewer->scenario == SCENARIO_UNFINISHED) {
            viewer->live_clock = false;
            (void)building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, viewer->clock.utc_ms + 60000, viewer->clock.utc_offset_seconds);
        } else {
            (void)building_clock_simulation_set_time(&viewer->simulation, &viewer->world, (uint8_t)(minutes / 60U), (uint8_t)(minutes % 60U));
        }
        break;
    }
    case SDLK_i:
        viewer->overlays.node_ids = !viewer->overlays.node_ids;
        viewer->overlays.navigation |= viewer->overlays.node_ids;
        break;
    case SDLK_l:
        viewer->overlays.locations = !viewer->overlays.locations;
        break;
    case SDLK_h:
        viewer->overlays.hazards = !viewer->overlays.hazards;
        break;
    case SDLK_w:
        viewer->overlays.worker_routes = !viewer->overlays.worker_routes;
        break;
    case SDLK_d:
        viewer->overlays.digit_areas = !viewer->overlays.digit_areas;
        break;
    case SDLK_s:
        save_interactive_screenshot(surface);
        break;
    case SDLK_PLUS:
    case SDLK_EQUALS:
    case SDLK_KP_PLUS:
        if (!viewer->live_clock && viewer->speed < 8U) {
            viewer->speed *= 2U;
        }
        break;
    case SDLK_MINUS:
    case SDLK_KP_MINUS:
        if (viewer->speed > 1U) {
            viewer->speed /= 2U;
        }
        break;
    default:
        break;
    }
}

typedef struct {
    uint32_t attempted[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint32_t stages[BUILDING_CLOCK_TOPOLOGY_COUNT][DIAGNOSTIC_STAGE_COUNT];
    uint32_t preliminary_reasons[BUILDING_CLOCK_TOPOLOGY_COUNT][BUILDING_CLOCK_PREVALIDATION_NEGATIVE_SPACE + 1U];
    uint32_t complete_reasons[BUILDING_CLOCK_TOPOLOGY_COUNT][BUILDING_CLOCK_COMPLETE_VALIDATION_DEBRIS_FOUNDATION_CONFLICT + 1U];
    uint32_t first_attempt[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint32_t accepted[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint64_t example_seed[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint32_t fallback_count;
    uint32_t hard_failure_count;
    uint32_t node_sum;
    uint8_t node_minimum;
    uint8_t node_maximum;
} topology_diagnostics_t;

static int run_diagnostics(uint32_t count) {
    topology_diagnostics_t diagnostics = {.node_minimum = UINT8_MAX};
    for (uint32_t index = 0U; index < count; index++) {
        const uint64_t seed = DEFAULT_SEED + NEXT_SEED_DELTA * index;
        building_clock_world_t candidate;
        building_clock_generate_candidate(&candidate, seed, BUILDING_CLOCK_GENERATOR_VERSION, 0U);
        diagnostics.first_attempt[candidate.topology_family]++;

        building_clock_world_t world;
        const building_clock_world_selection_result_t selection = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
        for (uint16_t record = 0U; record < selection.record_count; record++) {
            const building_clock_world_attempt_record_t* attempt = &selection.records[record];
            building_clock_generate_candidate(&candidate, attempt->root_seed, attempt->generator_version, attempt->attempt);
            const building_clock_topology_family_t family = candidate.topology_family;
            diagnostics.attempted[family]++;
            if ((unsigned int)attempt->stage < DIAGNOSTIC_STAGE_COUNT) {
                diagnostics.stages[family][attempt->stage]++;
            }
            if (attempt->stage == BUILDING_CLOCK_WORLD_ATTEMPT_PREVALIDATION_FAILED && attempt->prevalidation_reason <= BUILDING_CLOCK_PREVALIDATION_NEGATIVE_SPACE) {
                diagnostics.preliminary_reasons[family][attempt->prevalidation_reason]++;
            }
            if (attempt->stage == BUILDING_CLOCK_WORLD_ATTEMPT_COMPLETE_VALIDATION_FAILED && attempt->complete_validation_reason <= BUILDING_CLOCK_COMPLETE_VALIDATION_DEBRIS_FOUNDATION_CONFLICT) {
                diagnostics.complete_reasons[family][attempt->complete_validation_reason]++;
            }
        }
        if (selection.status == BUILDING_CLOCK_WORLD_SELECTION_HARD_FAILURE || selection.status == BUILDING_CLOCK_WORLD_SELECTION_INVALID_ARGUMENT) {
            diagnostics.hard_failure_count++;
            continue;
        }
        diagnostics.fallback_count += selection.fallback_used ? 1U : 0U;
        const building_clock_topology_family_t family = world.topology_family;
        if (diagnostics.accepted[family] == 0U) {
            diagnostics.example_seed[family] = seed;
        }
        diagnostics.accepted[family]++;
        diagnostics.node_sum += world.navigation.node_count;
        if (world.navigation.node_count < diagnostics.node_minimum) {
            diagnostics.node_minimum = world.navigation.node_count;
        }
        if (world.navigation.node_count > diagnostics.node_maximum) {
            diagnostics.node_maximum = world.navigation.node_count;
        }
    }

    printf("Topology diagnostics across %" PRIu32 " requested roots\n", count);
    puts("family                 first  attempts  prelim  nav  complete  accepted  final  example-seed");
    for (building_clock_topology_family_t family = 0; family < BUILDING_CLOCK_TOPOLOGY_COUNT; family++) {
        printf("%-22s %6" PRIu32 " %9" PRIu32 " %7" PRIu32 " %4" PRIu32 " %9" PRIu32 " %8" PRIu32 " %6" PRIu32 "  %016" PRIx64 "\n", topology_name(family), diagnostics.first_attempt[family],
               diagnostics.attempted[family], diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_PREVALIDATION_FAILED], diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_NAVIGATION_FAILED],
               diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_COMPLETE_VALIDATION_FAILED], diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_ACCEPTED], diagnostics.accepted[family],
               diagnostics.example_seed[family]);
        for (building_clock_prevalidation_reason_t reason = BUILDING_CLOCK_PREVALIDATION_NULL_WORLD; reason <= BUILDING_CLOCK_PREVALIDATION_NEGATIVE_SPACE; reason++) {
            if (diagnostics.preliminary_reasons[family][reason] != 0U) {
                printf("  preliminary: %s (%" PRIu32 ")\n", building_clock_prevalidation_reason_name(reason), diagnostics.preliminary_reasons[family][reason]);
            }
        }
        for (building_clock_complete_validation_reason_t reason = BUILDING_CLOCK_COMPLETE_VALIDATION_NULL_WORLD; reason <= BUILDING_CLOCK_COMPLETE_VALIDATION_DEBRIS_FOUNDATION_CONFLICT; reason++) {
            if (diagnostics.complete_reasons[family][reason] != 0U) {
                printf("  complete: %s (%" PRIu32 ")\n", building_clock_complete_validation_reason_name(reason), diagnostics.complete_reasons[family][reason]);
            }
        }
    }
    const uint32_t accepted_count = count - diagnostics.hard_failure_count;
    printf("fallbacks=%" PRIu32 " hard-failures=%" PRIu32 " navigation-nodes min=%u max=%u average=%.2f\n", diagnostics.fallback_count, diagnostics.hard_failure_count, diagnostics.node_minimum,
           diagnostics.node_maximum, accepted_count == 0U ? 0.0 : (double)diagnostics.node_sum / accepted_count);
    return diagnostics.hard_failure_count == 0U ? 0 : 1;
}

static viewer_scenario_t parse_scenario(const char* name) {
    if (strcmp(name, "accident") == 0)
        return SCENARIO_ACCIDENT;
    if (strcmp(name, "animals") == 0)
        return SCENARIO_ANIMALS;
    if (strcmp(name, "unfinished") == 0 || strcmp(name, "continuous") == 0) {
        return SCENARIO_UNFINISHED;
    }
    if (strcmp(name, "stable") == 0) {
        return SCENARIO_STABLE;
    }
    if (strcmp(name, "rollover") == 0) {
        return SCENARIO_ROLLOVER;
    }
    if (strcmp(name, "midnight") == 0) {
        return SCENARIO_MIDNIGHT;
    }
    if (strcmp(name, "single") == 0) {
        return SCENARIO_SINGLE;
    }
    return SCENARIO_COUNT;
}

static bool check_character_animation(SDL_Renderer* renderer, SDL_Surface* canvas, viewer_t* viewer, const char* sheet_path) {
    static const char* const names[] = {"IDLE",   "ASSIGN", "WALK",   "CLIMB",  "RIDE",   "CARRY", "PUSH",  "WAIT",  "TURN", "INSPECT",
                                        "HAMMER", "WINCH",  "SHOVEL", "DANGER", "UNPACK", "CHEER", "SMOKE", "DRINK", "REST", "WATCH"};
    if (building_clock_scene_capture(&viewer->world, &viewer->simulation, &viewer->scene) != BUILDING_CLOCK_SCENE_OK) {
        return false;
    }
    unsigned animated = 0U;
    for (unsigned state = 0U; state < sizeof(names) / sizeof(names[0]); state++) {
        uint32_t first = 0U;
        bool changed = false;
        for (unsigned frame = 0U; frame < 8U; frame++) {
            set_color(renderer, COLOR_BACKGROUND);
            (void)SDL_RenderClear(renderer);
            building_clock_worker_t* worker = &viewer->scene.state.workers[0];
            *worker = (building_clock_worker_t){
                .state = (building_clock_worker_state_kind_t)state,
                .position = {(int16_t)(frame * 3U), 0},
                .facing = BUILDING_CLOCK_FACING_RIGHT,
                .reserved_edge_id = (state == BUILDING_CLOCK_WORKER_WALK || state == BUILDING_CLOCK_WORKER_CLIMB || state == BUILDING_CLOCK_WORKER_CARRY) ? 0U : BUILDING_CLOCK_INVALID_EDGE_ID,
                .current_job_id = state == BUILDING_CLOCK_WORKER_FINISH_JOB ? 0U : BUILDING_CLOCK_INVALID_ID,
                .tended_builder_id = state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY ? 1U : BUILDING_CLOCK_INVALID_ID,
                .carried_debris_id = BUILDING_CLOCK_INVALID_ID,
                .carried_load_id = state == BUILDING_CLOCK_WORKER_CARRY ? 0U : BUILDING_CLOCK_INVALID_ID};
            viewer->scene.state.workers[1].rope.moved_vertically = true;
            viewer->scene.state.jobs[0].kind = BUILDING_CLOCK_JOB_STAGE_MATERIAL;
            viewer->scene.state.elapsed_ms = frame * 110U;
            worker->behavior_timer_ms = frame * 500U;
            viewer->scene.worker_presentation_positions[0] = (building_clock_point_t){240, 240};
            draw_worker(renderer, &viewer->scene, 0U, false);
            SDL_RenderPresent(renderer);
            uint32_t hash = UINT32_C(2166136261);
            for (int y = 205; y < 246; y++) {
                const uint32_t* row = (const uint32_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
                for (int x = 215; x < 265; x++) {
                    hash = (hash ^ row[x]) * UINT32_C(16777619);
                }
            }
            if (frame == 0U)
                first = hash;
            changed |= hash != first;
        }
        animated += changed ? 1U : 0U;
        if ((state == BUILDING_CLOCK_WORKER_WALK || state == BUILDING_CLOCK_WORKER_CLIMB || state == BUILDING_CLOCK_WORKER_CARRY || state == BUILDING_CLOCK_WORKER_HAMMER ||
             state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY || state == BUILDING_CLOCK_WORKER_CLEAR_DEBRIS || state == BUILDING_CLOCK_WORKER_INSPECT || state == BUILDING_CLOCK_WORKER_FINISH_JOB ||
             state == BUILDING_CLOCK_WORKER_SMOKE || state == BUILDING_CLOCK_WORKER_DRINK) &&
            !changed) {
            fprintf(stderr, "No visible animation for %s\n", names[state]);
            return false;
        }
    }
    if (sheet_path != NULL) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)SDL_RenderClear(renderer);
        for (unsigned state = 0U; state < sizeof(names) / sizeof(names[0]); state++) {
            draw_text(renderer, 5, 5 + (int)state * 23, 1, COLOR_STEEL, names[state]);
            for (unsigned frame = 0U; frame < 8U; frame++) {
                building_clock_worker_t* worker = &viewer->scene.state.workers[0];
                worker->state = (building_clock_worker_state_kind_t)state;
                worker->reserved_edge_id = state == BUILDING_CLOCK_WORKER_CLIMB || state == BUILDING_CLOCK_WORKER_WALK ? 0U : BUILDING_CLOCK_INVALID_EDGE_ID;
                worker->position.x = (int16_t)(frame * 3U);
                worker->current_job_id = state == BUILDING_CLOCK_WORKER_FINISH_JOB ? 0U : BUILDING_CLOCK_INVALID_ID;
                worker->tended_builder_id = state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY ? 1U : BUILDING_CLOCK_INVALID_ID;
                worker->carried_load_id = state == BUILDING_CLOCK_WORKER_CARRY ? 0U : BUILDING_CLOCK_INVALID_ID;
                viewer->scene.state.elapsed_ms = frame * 110U;
                worker->behavior_timer_ms = frame * 500U;
                viewer->scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)(135 + frame * 42U), (int16_t)(21 + state * 23U)};
                draw_worker(renderer, &viewer->scene, 0U, false);
            }
        }
        SDL_RenderPresent(renderer);
        if (!save_png(canvas, sheet_path))
            return false;
    }
    printf("Character animation checks passed: %u changing poses\n", animated);
    return true;
}

static bool check_animal_story(SDL_Renderer* renderer, viewer_t* viewer) {
    unsigned phases = 1U;
    while (viewer->simulation.state.animals.sequences_completed == 0U && viewer->simulation.state.elapsed_ms < 240000U) {
        const building_clock_animal_story_phase_t previous = viewer->simulation.state.animals.phase;
        const uint16_t mouse_jumps = viewer->simulation.state.animals.mouse_jumps, cat_jumps = viewer->simulation.state.animals.cat_jumps;
        advance_viewer(viewer, VIEW_STEP_MS);
        phases |= 1U << viewer->simulation.state.animals.phase;
        if (previous != viewer->simulation.state.animals.phase) {
            const building_clock_animal_story_t* s = &viewer->simulation.state.animals;
            printf("Animal phase: ms=%u phase=%u mouse=%d,%d cat=%d,%d\n", s->elapsed_ms, s->phase, s->mouse.position.x, s->mouse.position.y, s->cat.position.x, s->cat.position.y);
        }
        const building_clock_animal_story_t* s = &viewer->simulation.state.animals;
        if (mouse_jumps != s->mouse_jumps || cat_jumps != s->cat_jumps) {
            const bool mouse = mouse_jumps != s->mouse_jumps;
            const building_clock_animal_t* a = mouse ? &s->mouse : &s->cat;
            printf("Animal jump: ms=%u animal=%s at=%d,%d side=%d duration=%u\n", s->elapsed_ms, mouse ? "mouse" : "cat", a->position.x, a->position.y, a->jump_side, a->jump_duration_ms);
        }
        render_scene(renderer, viewer);
    }
    const building_clock_animal_story_t* story = &viewer->simulation.state.animals;
    if (phases != 4095U || story->sequences_completed != 1U || story->animals_exited != 2U || story->cheese_present || story->route_failures != 0U) {
        fprintf(stderr, "Incomplete animal story: phases=%u phase=%u completed=%u time=%u\n", phases, story->phase, story->sequences_completed, story->elapsed_ms);
        return false;
    }
    printf("Complete cat-and-mouse visual test: %u ms, %u route queries, %u ladder traversals\n", story->elapsed_ms, story->routes_planned, story->ladders_used);
    return true;
}

int main(int argc, char** argv) {
    viewer_t viewer = {
        .root_seed = DEFAULT_SEED,
        .generator_version = BUILDING_CLOCK_GENERATOR_VERSION,
        .scenario = SCENARIO_SINGLE,
        .paused = false,
        .running = true,
        .speed = 1U,
        .overlays = {0},
    };
    const char* screenshot_path = NULL;
    const char* sequence_directory = NULL;
    const char* animation_sheet = NULL;
    bool animation_check = false;
    bool animal_check = false;
    uint32_t frame_ms = 100U;
    uint32_t duration_ms = 0U;
    uint32_t sequence_start_ms = 0U;
    uint32_t diagnostic_count = 0U;
    for (int argument = 1; argument < argc; argument++) {
        if (strcmp(argv[argument], "--help") == 0 || strcmp(argv[argument], "-h") == 0) {
            print_help(argv[0]);
            return 0;
        } else if (strcmp(argv[argument], "--seed") == 0 && argument + 1 < argc) {
            viewer.root_seed = strtoull(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--scenario") == 0 && argument + 1 < argc) {
            viewer.scenario = parse_scenario(argv[++argument]);
            if (viewer.scenario == SCENARIO_COUNT) {
                fprintf(stderr, "Unknown scenario '%s'; use --help\n", argv[argument]);
                return 2;
            }
        } else if (strcmp(argv[argument], "--no-crane") == 0) {
            viewer.manual_crane = true;
        } else if (strcmp(argv[argument], "--live-clock") == 0) {
            viewer.live_clock = true;
            viewer.scenario = SCENARIO_UNFINISHED;
        } else if (strcmp(argv[argument], "--no-preparation") == 0) {
            viewer.no_preparation = true;
        } else if (strcmp(argv[argument], "--clock-start") == 0 && argument + 1 < argc) {
            unsigned year, month, day, hour, minute, second;
            char extra;
            if (sscanf(argv[++argument], "%4u-%2u-%2uT%2u:%2u:%2u%c", &year, &month, &day, &hour, &minute, &second, &extra) != 6) {
                fprintf(stderr, "Invalid clock start: use YYYY-MM-DDTHH:MM:SS\n");
                return 2;
            }
            viewer.clock_start = (building_clock_local_time_t){
                .date = {.year = (uint16_t)year, .month = (uint8_t)month, .day = (uint8_t)day}, .hour = (uint8_t)hour, .minute = (uint8_t)minute, .second = (uint8_t)second};
            int64_t epoch;
            if (!building_clock_epoch_ms(&viewer.clock_start, 0, &epoch)) {
                fprintf(stderr, "Clock start is not a valid Gregorian date/time\n");
                return 2;
            }
            viewer.has_clock_start = true;
        } else if (strcmp(argv[argument], "--cat-mouse") == 0) {
            viewer.force_animals = true;
        } else if (strcmp(argv[argument], "--no-animals") == 0) {
            viewer.no_animals = true;
        } else if (strcmp(argv[argument], "--no-accidents") == 0) {
            viewer.no_accidents = true;
        } else if (strcmp(argv[argument], "--afterlife") == 0 && argument + 1 < argc) {
            const char* name = argv[++argument];
            if (strcmp(name, "heaven") == 0)
                viewer.afterlife = BUILDING_CLOCK_AFTERLIFE_HEAVEN;
            else if (strcmp(name, "hell") == 0)
                viewer.afterlife = BUILDING_CLOCK_AFTERLIFE_HELL;
            else if (strcmp(name, "auto") != 0) {
                fprintf(stderr, "Unknown afterlife: %s\n", name);
                return 2;
            }
        } else if (strcmp(argv[argument], "--animal-check") == 0) {
            animal_check = true;
            viewer.scenario = SCENARIO_ANIMALS;
            viewer.force_animals = true;
        } else if (strcmp(argv[argument], "--interrupt-at-ms") == 0 && argument + 1 < argc) {
            viewer.interrupt_at_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
            if (viewer.interrupt_at_ms % VIEW_STEP_MS != 0U) {
                fprintf(stderr, "Interruption time must be a multiple of 50 ms\n");
                return 2;
            }
        } else if (strcmp(argv[argument], "--screenshot") == 0 && argument + 1 < argc) {
            screenshot_path = argv[++argument];
        } else if (strcmp(argv[argument], "--sequence") == 0 && argument + 1 < argc) {
            sequence_directory = argv[++argument];
        } else if (strcmp(argv[argument], "--sequence-start-ms") == 0 && argument + 1 < argc) {
            sequence_start_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--frame-ms") == 0 && argument + 1 < argc) {
            frame_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--animation-check") == 0) {
            animation_check = true;
        } else if (strcmp(argv[argument], "--animation-sheet") == 0 && argument + 1 < argc) {
            animation_check = true;
            animation_sheet = argv[++argument];
        } else if (strcmp(argv[argument], "--duration-ms") == 0 && argument + 1 < argc) {
            duration_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--diagnose") == 0 && argument + 1 < argc) {
            diagnostic_count = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--all-overlays") == 0) {
            viewer.overlays = (viewer_overlays_t){true, true, true, true, true, true, true};
        } else {
            fprintf(stderr, "Unknown option or missing argument: %s; use --help\n", argv[argument]);
            return 2;
        }
    }
    if (diagnostic_count > 0U) {
        return run_diagnostics(diagnostic_count);
    }
    if (viewer.live_clock || viewer.has_clock_start)
        viewer.scenario = SCENARIO_UNFINISHED;
    if (viewer.live_clock && viewer.has_clock_start) {
        fprintf(stderr, "Choose --live-clock or --clock-start, not both\n");
        return 2;
    }
    if (viewer.no_animals && (viewer.force_animals || viewer.scenario == SCENARIO_ANIMALS)) {
        fprintf(stderr, "--no-animals cannot be combined with an immediate animal story\n");
        return 2;
    }
    if (viewer.scenario == SCENARIO_ANIMALS && sequence_directory != NULL && duration_ms == 0U)
        duration_ms = 240000U;
    if (viewer.scenario == SCENARIO_ACCIDENT && sequence_directory != NULL && duration_ms == 0U)
        duration_ms = 22000U;
    if (!reset_viewer(&viewer, true)) {
        return 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, BUILDING_CLOCK_WORLD_WIDTH, BUILDING_CLOCK_WORLD_HEIGHT, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* renderer = canvas == NULL ? NULL : SDL_CreateSoftwareRenderer(canvas);
    if (canvas == NULL || renderer == NULL) {
        fprintf(stderr, "Unable to create software canvas: %s\n", SDL_GetError());
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 1;
    }
    if (sequence_start_ms != 0U && (sequence_directory == NULL || sequence_start_ms % VIEW_STEP_MS != 0U)) {
        fprintf(stderr, "Sequence start requires --sequence and a multiple of 50 ms\n");
        SDL_DestroyRenderer(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 2;
    }
    if (animation_check || animal_check || sequence_directory != NULL) {
        bool success = true;
        if (animal_check) {
            success = check_animal_story(renderer, &viewer);
        } else if (animation_check) {
            success = check_character_animation(renderer, canvas, &viewer, animation_sheet);
        } else if (frame_ms == 0U || frame_ms % VIEW_STEP_MS != 0U) {
            fprintf(stderr, "Sequence interval must be a positive multiple of 50 ms\n");
            success = false;
        } else {
            advance_viewer(&viewer, sequence_start_ms);
            printf("Sequence starts at simulation ms=%" PRIu64 "\n", viewer.simulation.state.elapsed_ms);
            uint32_t elapsed = 0U;
            unsigned frame = 0U;
            for (;;) {
                render_scene(renderer, &viewer);
                char path[1024];
                const int length = snprintf(path, sizeof(path), "%s/%06u.png", sequence_directory, frame++);
                if (length < 0 || (size_t)length >= sizeof(path) || !save_png(canvas, path)) {
                    success = false;
                    break;
                }
                if (elapsed == duration_ms || (viewer.scenario == SCENARIO_ANIMALS && viewer.simulation.state.animals.sequences_completed != 0U))
                    break;
                const uint32_t delta = duration_ms - elapsed < frame_ms ? duration_ms - elapsed : frame_ms;
                advance_viewer(&viewer, delta);
                elapsed += delta;
            }
        }
        SDL_DestroyRenderer(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return success ? 0 : 1;
    }
    if (screenshot_path != NULL) {
        advance_viewer(&viewer, duration_ms);
        render_scene(renderer, &viewer);
        save_screenshot(canvas, screenshot_path);
        SDL_DestroyRenderer(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 0;
    }

    SDL_Window* window = SDL_CreateWindow("Building Clock semantic viewer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, BUILDING_CLOCK_WORLD_WIDTH * VIEW_SCALE,
                                          BUILDING_CLOCK_WORLD_HEIGHT * VIEW_SCALE, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (window == NULL) {
        fprintf(stderr, "Unable to create window: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 1;
    }
    print_controls();
    uint32_t previous_ticks = SDL_GetTicks();
    uint32_t accumulated_ms = 0U;
    while (viewer.running) {
        SDL_Event event;
        while (SDL_PollEvent(&event) != 0) {
            if (event.type == SDL_QUIT) {
                viewer.running = false;
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
                handle_key(&viewer, canvas, event.key.keysym.sym);
            }
        }
        const uint32_t now = SDL_GetTicks();
        const uint32_t frame_ms = now - previous_ticks;
        previous_ticks = now;
        if (!viewer.paused) {
            accumulated_ms += frame_ms * viewer.speed;
            while (accumulated_ms >= VIEW_STEP_MS) {
                advance_viewer(&viewer, VIEW_STEP_MS);
                accumulated_ms -= VIEW_STEP_MS;
            }
        }
        render_scene(renderer, &viewer);
        SDL_Surface* window_surface = SDL_GetWindowSurface(window);
        if (window_surface != NULL) {
            (void)SDL_BlitScaled(canvas, NULL, window_surface, NULL);
            (void)SDL_UpdateWindowSurface(window);
        }
        SDL_Delay(10U);
    }
    SDL_DestroyWindow(window);
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(canvas);
    SDL_Quit();
    return 0;
}
