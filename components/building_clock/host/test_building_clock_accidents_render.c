/* Exercise the actual SDL drawing and simulation, not alternate animations. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#define main building_clock_viewer_main
#include "building_clock_viewer.c"
#undef main
#include <assert.h>

static viewer_t viewer;

static unsigned count_color(SDL_Surface* canvas, building_clock_draw_color_t color) {
    unsigned count = 0U;
    const uint32_t pixel = SDL_MapRGBA(canvas->format, color.r, color.g, color.b, color.a);
    for (int y = 0; y < canvas->h; y++) {
        const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
        for (int x = 0; x < canvas->w; x++)
            count += row[x] == pixel ? 1U : 0U;
    }
    return count;
}

static void sequence(building_clock_surface_t* renderer, SDL_Surface* canvas, building_clock_afterlife_t fate) {
    viewer = (viewer_t){.root_seed = DEFAULT_SEED, .generator_version = BUILDING_CLOCK_GENERATOR_VERSION, .scenario = SCENARIO_ACCIDENT, .afterlife = fate, .no_accidents = true};
    assert(reset_viewer(&viewer, true));
    unsigned maximum_splash = 0U, maximum_departure = 0U, falling_frames = 0U;
    const building_clock_draw_color_t red = {229, 36, 51, 255}, white = {255, 253, 240, 255};
    for (unsigned frame = 0U; frame < 520U; frame++) {
        const building_clock_simulation_t before = viewer.simulation;
        render_scene(renderer, &viewer);
        assert(memcmp(&before, &viewer.simulation, sizeof(before)) == 0);
        const building_clock_accident_t* a = &viewer.scene.state.accident;
        if (a->phase == BUILDING_CLOCK_ACCIDENT_FALL) {
            assert(viewer.scene.state.workers[a->worker_id].position.y < a->impact.y);
            falling_frames++;
        }
        if (a->phase == BUILDING_CLOCK_ACCIDENT_AFTERMATH) {
            const uint32_t age = a->elapsed_ms - a->impact_ms;
            if (age < 900U) {
                assert(viewer.scene.state.workers[a->worker_id].presence == BUILDING_CLOCK_WORKER_ABSENT);
                const unsigned pixels = count_color(canvas, red);
                maximum_splash = pixels > maximum_splash ? pixels : maximum_splash;
            } else if (age < 3000U) {
                const unsigned pixels = count_color(canvas, fate == BUILDING_CLOCK_AFTERLIFE_HEAVEN ? white : red);
                maximum_departure = pixels > maximum_departure ? pixels : maximum_departure;
            }
        }
        if (a->phase == BUILDING_CLOCK_ACCIDENT_IDLE)
            break;
        advance_viewer(&viewer, 50U);
    }
    assert(falling_frames >= 6U && maximum_splash >= 20U && maximum_departure >= 60U);
    assert(viewer.simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE && viewer.simulation.state.accident.replacements == 1U);
    printf("SDL %s: %u falling frames, peak splash=%u red pixels, departure=%u opaque pixels; replacement joined\n", fate == BUILDING_CLOCK_AFTERLIFE_HEAVEN ? "heaven" : "hell", falling_frames,
           maximum_splash, maximum_departure);
}

static void benchmark(building_clock_surface_t* renderer) {
    for (unsigned phase = 0U; phase < 3U; phase++) {
        viewer.scene.state.accident.phase = phase == 0U ? BUILDING_CLOCK_ACCIDENT_IDLE : BUILDING_CLOCK_ACCIDENT_AFTERMATH;
        viewer.scene.state.accident.elapsed_ms = viewer.scene.state.accident.impact_ms + (phase == 1U ? 350U : 2000U);
        const clock_t start = clock();
        for (unsigned frame = 0U; frame < 5000U; frame++) {
            draw_accident(renderer, &viewer.scene);
            building_clock_sdl_surface_present(renderer);
        }
        printf("SDL accident drawing phase=%u: %.3f us/frame including software present (host only)\n", phase, (double)(clock() - start) * 1e6 / CLOCKS_PER_SEC / 5000.0);
    }
}

/* Solid wing silhouettes: feathers only shape the outside edge, never holes. */
static void draw_full_angel_wings(building_clock_surface_t* renderer, unsigned study, unsigned frame, int x, int y, building_clock_draw_color_t white) {
    static const struct {
        unsigned width;
        int top[14];
        int bottom[14];
    } wings[7] = {
        {12U, {0, -1, -2, -3, -4, -4, -4, -4, -3, -2, -1, 0}, {4, 5, 6, 7, 7, 7, 7, 6, 6, 5, 3, 2}},
        {14U, {0, -1, -2, -3, -4, -4, -4, -3, -3, -2, -2, -1, 0, 1}, {4, 5, 6, 6, 7, 7, 7, 7, 6, 6, 5, 4, 3, 2}},
        {11U, {0, -2, -3, -4, -5, -5, -5, -4, -3, -2, 0}, {4, 6, 7, 8, 8, 8, 8, 7, 6, 5, 2}},
        {13U, {0, -1, -2, -3, -4, -4, -4, -3, -3, -2, -1, 0, 1}, {4, 5, 6, 7, 8, 7, 8, 7, 6, 7, 5, 4, 3}},
        {12U, {0, -1, -2, -3, -3, -3, -3, -2, -2, -1, 0, 1}, {4, 5, 6, 6, 7, 7, 7, 6, 6, 5, 4, 3}},
        {9U, {0, -1, -2, -3, -3, -3, -2, -1, 0}, {4, 5, 6, 6, 6, 6, 5, 4, 2}},
        {14U, {0, -1, -2, -3, -4, -4, -4, -4, -3, -2, -2, -1, 0, 1}, {4, 5, 6, 7, 8, 8, 8, 8, 7, 7, 6, 5, 4, 3}},
    };
    static const int flap[6] = {-8, -4, 1, 5, 1, -4};
    assert(study < 7U);
    const int width = (int)wings[study].width;
    const int movement = study == 4U ? flap[frame] * 3 / 4 - 4 : flap[frame];
    for (int side = -1; side <= 1; side += 2) {
        for (int column = 0; column < width; column++) {
            const int shift = movement * (column + 1) / width;
            const int top = y - 11 + wings[study].top[column] + shift;
            const int bottom = y - 11 + wings[study].bottom[column] + shift;
            fill_rect(renderer, x + side * (column + 3), top, 1, bottom - top + 1, white);
            if (study == 6U && column >= 4 && column < width - 2) {
                const building_clock_draw_color_t feather = {195, 206, 225, 255};
                fill_rect(renderer, x + side * (column + 3), bottom - 3, 1, 1, feather);
                if (column < 9)
                    fill_rect(renderer, x + side * (column + 3), bottom - 6, 1, 1, feather);
            }
        }
    }
}

/* Column A calls the game drawing; design 8 preserves selected C's dove wings. */
static void draw_angel_study(building_clock_surface_t* renderer, unsigned design, unsigned appearance, uint32_t age, int x, int y) {
    if (design == 0U) {
        building_clock_scene_snapshot_t scene = {0};
        scene.state.accident = (building_clock_accident_t){.phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH, .elapsed_ms = age, .impact = {240, 240}, .heaven = true, .appearance = (uint8_t)appearance};
        building_clock_point_t p;
        assert(building_clock_accident_departure(&scene.state.accident, age, &p));
        scene.state.accident.impact = (building_clock_point_t){(int16_t)(240 + x - p.x), (int16_t)(240 + y - p.y)};
        draw_accident(renderer, &scene);
        return;
    }
    const building_clock_draw_color_t white = {255, 253, 240, 255};
    const unsigned frame = age / 120U % 6U;
    static const int flap[6] = {-10, -6, 0, 5, 0, -6};
    if (design >= 7U) {
        draw_full_angel_wings(renderer, design - 7U, frame, x, y, white);
    } else {
        for (int side = -1; side <= 1; side += 2) {
            for (int feather = 0; feather < 4; feather++) {
                const int reach = design == 2U ? 5 + feather : design == 4U ? 8 + feather * 2 : design >= 5U ? 6 + feather * 2 : 7 + feather * 2;
                const int tip_y = design == 3U   ? y - 19 + flap[frame] / 2 + feather * 2
                                  : design == 5U ? y - 13 + flap[frame] + feather * 3
                                  : design == 6U ? y - 11 + flap[frame] / 2 + feather * 2
                                                 : y - 11 + flap[frame] + feather * 2;
                draw_limb(renderer, x + side * 2, y - 9, x + side * reach, tip_y, white);
                fill_rect(renderer, x + side * reach - 1, tip_y, design == 2U || design == 6U ? 3 : 2, design == 5U ? 6 : 4, white);
            }
        }
    }
    fill_rect(renderer, x - 3, y - 24, 7, 1, COLOR_LADDER);
    fill_rect(renderer, x - 4, y - 23, 1, 2, COLOR_LADDER);
    fill_rect(renderer, x + 4, y - 23, 1, 2, COLOR_LADDER);
    fill_rect(renderer, x - 2, y - 17, 6, 5, white);
    fill_rect(renderer, x - 3, y - 19, appearance == 0U ? 7 : 9, 2, white);
    fill_rect(renderer, x + 2, y - 16, 1, 1, COLOR_BACKGROUND);
    fill_rect(renderer, x + 1, y - 13, 3, 1, COLOR_BACKGROUND);
    fill_rect(renderer, x - 2, y - 11, 5, 7, white);
    if (design == 1U || design >= 4U) {
        fill_rect(renderer, x - 3, y - 7, 7, 4, white);
        fill_rect(renderer, x - 4, y - 3, 9, design == 5U ? 4 : 2, white);
        if (design == 6U) {
            fill_rect(renderer, x - 5, y - 2, 11, 3, white);
            fill_rect(renderer, x - 2, y, 1, 1, COLOR_BACKGROUND);
            fill_rect(renderer, x + 2, y, 1, 1, COLOR_BACKGROUND);
        }
    } else {
        draw_limb(renderer, x - 1, y - 4, x - 3, y - (int)frame % 3, white);
        draw_limb(renderer, x + 2, y - 4, x + 4, y - 2 + (int)frame % 3, white);
    }
    draw_limb(renderer, x - 2, y - 10, x - 5, y - 6 - (int)frame % 3, white);
    draw_limb(renderer, x + 2, y - 10, x + 6, y - 7 + (int)frame % 2, white);
}

static void check_selected_angel(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    uint32_t reference[40][40];
    for (unsigned appearance = 0U; appearance < 2U; appearance++) {
        for (unsigned frame = 0U; frame < 6U; frame++) {
            const uint32_t age = 900U + frame * 120U;
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_angel_study(renderer, 8U, 0U, age, 240, 240);
            building_clock_sdl_surface_present(renderer);
            for (unsigned row = 0U; row < 40U; row++)
                memcpy(reference[row], (const uint8_t*)canvas->pixels + (210U + row) * (unsigned)canvas->pitch + 220U * sizeof(uint32_t), sizeof(reference[row]));
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_angel_study(renderer, 0U, appearance, age, 240, 240);
            building_clock_sdl_surface_present(renderer);
            for (unsigned row = 0U; row < 40U; row++)
                assert(memcmp(reference[row], (const uint8_t*)canvas->pixels + (210U + row) * (unsigned)canvas->pitch + 220U * sizeof(uint32_t), sizeof(reference[row])) == 0);
        }
    }
    puts("Selected angel matches C dove wings pixel-for-pixel: one hard hat for both worker caps, all six wing frames");
}

static void save_angel_sheets(const char* directory, bool feather_variants, bool full_wings) {
    static const char* labels[] = {"A CURRENT", "B FEATHER FAN", "C COMPACT", "D UPSWEPT"};
    static const char* feather_labels[] = {"B REFERENCE", "B1 BROAD WINGS", "B2 LONG FEATHERS", "B3 BELL ROBE"};
    static const char* full_labels[] = {"A CURRENT", "B SOFT FAN", "C DOVE", "D ROUNDED", "E LONG FEATHERS", "F UPLIFTED", "G SMALL WINGS", "H LAYERED"};
    static const int bob[6] = {0, -1, -2, -1, 0, 1};
    const unsigned columns = full_wings ? 8U : 4U;
    SDL_Surface* sheet = SDL_CreateRGBSurfaceWithFormat(0, (int)columns * 200, 220, 16, SDL_PIXELFORMAT_RGB565);
    assert(sheet != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(sheet);
    assert(renderer != NULL);
    for (unsigned frame = 0U; frame < 72U; frame++) {
        const uint32_t age = 900U + frame * 50U;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 10, 1, COLOR_WORKER,
                  full_wings         ? "ANGELS / A IS CURRENT / SEVEN FULL-WING STUDIES / SAME BODY / PREVIEW ONLY"
                  : feather_variants ? "ANGELS / B REFERENCE + THREE VARIANTS / PREVIEW ONLY"
                                     : "ANGELS / A IS CURRENT GAME ART / B-D PREVIEW ONLY");
        for (unsigned column = 0U; column < columns; column++) {
            const int left = (int)column * 200;
            const unsigned design = full_wings ? column == 0U ? 0U : column + 6U : feather_variants ? column == 0U ? 1U : column + 3U : column;
            draw_text(renderer, left + 10, 34, 1, COLOR_WORKER, full_wings ? full_labels[column] : feather_variants ? feather_labels[column] : labels[column]);
            draw_text(renderer, left + 10, 48, 1, COLOR_BOOTS, "NATIVE       EXACT 4X");
            const int top = 70;
            draw_text(renderer, left + 10, top, 1, COLOR_WORKER, "HARD HAT");
            const int offset = bob[age / 120U % 6U];
            draw_angel_study(renderer, design, 0U, age, left + 30, top + 65 + offset);
            (void)building_clock_sdl_surface_scale(renderer, 4.0f, 4.0f);
            draw_angel_study(renderer, design, 0U, age, (left + 128) / 4, (top + 116) / 4 + offset);
            (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
        }
        building_clock_sdl_surface_present(renderer);
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/angel_%02u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(sheet, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(sheet);
    printf("Angel contact sheet: 72 frames at 50 ms in %s; game art unchanged\n", directory);
}

/* Fixed local silhouettes rotate at the base. The last study uses fixed-length
 * links with delayed angles; no endpoint is independently stretched. */
static unsigned demon_tail_points(unsigned style, uint32_t age, building_clock_point_t points[6]) {
    static const building_clock_point_t shapes[6][6] = {
        {{0, 0}, {-4, 1}, {-8, 0}, {-10, -3}, {-10, -5}},          {{0, 0}, {-4, 2}, {-9, 2}, {-12, -1}, {-12, -4}}, {{0, 0}, {-5, 2}, {-9, 4}, {-12, 3}, {-13, 1}},
        {{0, 0}, {-4, 1}, {-8, 0}, {-10, -3}, {-8, -5}, {-6, -4}}, {{0, 0}, {-4, 2}, {-8, 2}, {-12, 0}, {-14, -2}},  {{0, 0}, {-4, 1}, {-8, 1}, {-12, 0}},
    };
    static const unsigned counts[6] = {5U, 5U, 5U, 6U, 5U, 4U};
    static const int angle[12] = {0, 1, 2, 3, 2, 1, 0, -1, -2, -3, -2, -1};
    static const int gentle_cos[4] = {256, 255, 252, 247}, gentle_sin[4] = {0, 22, 44, 66};
    static const int broad_cos[4] = {256, 252, 241, 222}, broad_sin[4] = {0, 44, 88, 128};
    assert(style >= 1U && style <= 7U);
    const unsigned phase = age / 60U % 12U;
    const unsigned count = style == 7U ? 5U : counts[style - 1U];
    int wave_x = 0, wave_y = 0;
    for (unsigned point = 0U; point < count; point++) {
        const unsigned lag = style == 7U ? point * 2U : 0U;
        const int step = angle[(phase + 12U - lag + style % 3U) % 12U];
        const int magnitude = step < 0 ? -step : step;
        const bool gentle = style == 1U || style == 4U;
        const int c = gentle ? gentle_cos[magnitude] : broad_cos[magnitude];
        const int s = (step < 0 ? -1 : 1) * (gentle ? gentle_sin[magnitude] : broad_sin[magnitude]);
        int px, py;
        if (style == 7U) {
            if (point != 0U) {
                wave_x -= 4 * c;
                wave_y -= 4 * s;
            }
            px = wave_x;
            py = wave_y;
        } else {
            const building_clock_point_t p = shapes[style - 1U][point];
            px = p.x * c - p.y * s;
            py = p.x * s + p.y * c;
        }
        points[point] = (building_clock_point_t){(int16_t)((px + (px < 0 ? -128 : 128)) / 256), (int16_t)((py + (py < 0 ? -128 : 128)) / 256)};
    }
    return count;
}

static void draw_demon_tail_study(building_clock_surface_t* renderer, unsigned style, uint32_t age, int x, int y, building_clock_draw_color_t red) {
    building_clock_point_t points[6];
    const unsigned count = demon_tail_points(style, age, points);
    const int root_x = x - 3, root_y = y - 6;
    for (unsigned point = 1U; point < count; point++)
        draw_limb(renderer, root_x + points[point - 1U].x, root_y + points[point - 1U].y, root_x + points[point].x, root_y + points[point].y, red);
    const building_clock_point_t tip = points[count - 1U], before = points[count - 2U];
    const int dx = tip.x - before.x, dy = tip.y - before.y;
    const int span = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
    assert(span != 0);
    const int tip_x = root_x + tip.x + dx * 2 / span, tip_y = root_y + tip.y + dy * 2 / span;
    const int side_x = -dy * 2 / span, side_y = dx * 2 / span;
    draw_limb(renderer, tip_x, tip_y, root_x + tip.x + side_x, root_y + tip.y + side_y, red);
    draw_limb(renderer, tip_x, tip_y, root_x + tip.x - side_x, root_y + tip.y - side_y, red);
    draw_limb(renderer, root_x + tip.x + side_x, root_y + tip.y + side_y, root_x + tip.x - side_x, root_y + tip.y - side_y, red);
}

/* Demon studies stay in the host review tool, never in simulation state. */
static void draw_demon_study(building_clock_surface_t* renderer, unsigned design, uint32_t age, int x, int y, unsigned tail_style) {
    if (design == 0U) {
        building_clock_scene_snapshot_t scene = {0};
        scene.state.accident = (building_clock_accident_t){.phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH, .elapsed_ms = age, .impact = {240, 100}};
        building_clock_point_t p;
        assert(building_clock_accident_departure(&scene.state.accident, age, &p));
        scene.state.accident.impact = (building_clock_point_t){(int16_t)(240 + x - p.x), (int16_t)(100 + y - p.y)};
        draw_accident(renderer, &scene);
        return;
    }
    const building_clock_draw_color_t red = {229, 36, 51, 255};
    const building_clock_draw_color_t shade = design == 4U ? red : (building_clock_draw_color_t){139, 29, 49, 255};
    const building_clock_draw_color_t horn = design == 4U ? red : (building_clock_draw_color_t){244, 213, 157, 255};
    const building_clock_draw_color_t eye = design == 4U ? COLOR_BACKGROUND : (building_clock_draw_color_t){248, 231, 111, 255};
    const unsigned frame = age / 120U % 6U;
    static const int kick[6] = {-2, -1, 1, 2, 1, -1};
    const int swing = kick[frame];
    const int head = y - (design == 1U || design >= 4U ? 15 : 18);
    if (design >= 5U && design <= 9U) {
        static const int flap[6] = {-6, -3, 1, 4, 1, -3};
        const int reach = design == 7U ? 9 : design == 8U ? 16 : design == 6U ? 12 : 14;
        const building_clock_draw_color_t membrane = design == 6U ? (building_clock_draw_color_t){189, 47, 71, 255} : design == 9U ? red : shade;
        for (int side = -1; side <= 1; side += 2) {
            for (int span = 3; span <= reach; span++) {
                const int top = y - 11 + flap[frame] * span / reach - (design == 6U ? span * (reach - span) / 18 : span / 3);
                const int depth = design == 7U ? 3 : 6 - span * 3 / reach;
                const int notch = design == 6U ? 0 : span % 4 == 0 ? 2 : 0;
                fill_rect(renderer, x + side * span, top, 1, depth - notch, membrane);
                fill_rect(renderer, x + side * span, top, 1, 1, red);
            }
            draw_limb(renderer, x + side * 3, y - 9, x + side * reach, y - 11 + flap[frame] - (design == 6U ? 0 : reach / 3), red);
        }
    }
    if (tail_style != 0U) {
        draw_demon_tail_study(renderer, tail_style, age, x, y, red);
    } else {
        const int tail_y = y - 4 + swing;
        draw_limb(renderer, x - 3, y - 6, x - 9, tail_y, red);
        draw_limb(renderer, x - 9, tail_y, x - 12, y - 10 - swing, red);
        fill_rect(renderer, x - 13, y - 12 - swing, 3, 2, red);
        fill_rect(renderer, x - 12, y - 14 - swing, 1, 3, red);
        if (design == 10U) {
            draw_limb(renderer, x - 12, y - 12 - swing, x - 8, y - 15 - swing, red);
            fill_rect(renderer, x - 9, y - 17 - swing, 3, 3, red);
        }
    }
    /* A fork that moves with the hand, rather than a detached accessory. */
    const int fork_x = x + 10 + swing / 2;
    draw_limb(renderer, fork_x, y - 2, fork_x, y - 24, horn);
    draw_limb(renderer, fork_x - 3, y - 24, fork_x - 3, y - 20, horn);
    draw_limb(renderer, fork_x + 3, y - 24, fork_x + 3, y - 20, horn);
    draw_limb(renderer, fork_x - 3, y - 20, fork_x + 3, y - 20, horn);
    if (design == 1U || design >= 4U) {
        fill_rect(renderer, x - 4, y - 10, 8, 6, red);
        fill_rect(renderer, x - 3, head, 7, 6, red);
        fill_rect(renderer, x - 4, head - 3 - (design == 10U ? 2 : 0), 2, design == 10U ? 6 : 4, horn);
        fill_rect(renderer, x + 3, head - 3 - (design == 10U ? 2 : 0), 2, design == 10U ? 6 : 4, horn);
        fill_rect(renderer, x - 3, head - 4, 1, 2, horn);
        fill_rect(renderer, x + 2, head - 4, 1, 2, horn);
        fill_rect(renderer, x - 2, head + 2, 2, design == 10U ? 2 : 1, eye);
        fill_rect(renderer, x + 2, head + 2, 2, design == 10U ? 2 : 1, eye);
        fill_rect(renderer, x, head + 4, 2, 1, COLOR_BACKGROUND);
    } else if (design == 2U) {
        fill_rect(renderer, x - 3, y - 11, 7, 7, red);
        fill_rect(renderer, x - 2, head, 6, 6, red);
        fill_rect(renderer, x - 3, head - 2, 7, 2, red);
        fill_rect(renderer, x - 4, head, 9, 1, shade);
        fill_rect(renderer, x - 3, head - 5, 2, 4, horn);
        fill_rect(renderer, x + 3, head - 5, 2, 4, horn);
        fill_rect(renderer, x - 3, head - 6, 1, 2, horn);
        fill_rect(renderer, x + 4, head - 6, 1, 2, horn);
        fill_rect(renderer, x + 2, head + 2, 1, 1, eye);
        fill_rect(renderer, x + 3, head + 3, 2, 1, red);
        fill_rect(renderer, x + 1, head + 4, 3, 1, COLOR_BACKGROUND);
        fill_rect(renderer, x - 2, y - 10, 1, 5, shade);
        fill_rect(renderer, x + 2, y - 10, 1, 5, shade);
    } else {
        fill_rect(renderer, x - 2, y - 12, 5, 8, red);
        fill_rect(renderer, x - 3, head, 7, 5, red);
        fill_rect(renderer, x + 3, head + 3, 2, 1, red);
        draw_limb(renderer, x - 2, head, x - 4, head - 4, horn);
        draw_limb(renderer, x + 3, head, x + 5, head - 4, horn);
        fill_rect(renderer, x - 2, head + 2, 2, 1, eye);
        fill_rect(renderer, x + 2, head + 2, 2, 1, eye);
        fill_rect(renderer, x - 2, head + 1, 1, 1, shade);
        fill_rect(renderer, x + 3, head + 1, 1, 1, shade);
        fill_rect(renderer, x, head + 5, 2, 2, shade);
    }
    draw_limb(renderer, x - 2, y - 10, x - 6, y - 8 + swing, red);
    draw_limb(renderer, x + 3, y - 10, fork_x, y - 9 + swing / 2, red);
    draw_limb(renderer, x - 1, y - 4, x - 3 - swing, y - 1, red);
    draw_limb(renderer, x + 2, y - 4, x + 4 + swing, y - 2, red);
    fill_rect(renderer, x - 4 - swing, y - 1, 3, 2, shade);
    fill_rect(renderer, x + 3 + swing, y - 2, 3, 2, shade);
}

static void save_demon_sheets(const char* directory, bool imp_variants, bool tail_variants) {
    static const char* labels[] = {"A CURRENT", "B LITTLE IMP", "C HORNED WORKER", "D SURLY DEVIL"};
    static const char* imp_labels[] = {"B REFERENCE", "B1 ALL RED", "B2 BAT WINGS", "B3 ROUND WINGS", "B4 TINY WINGS", "B5 BROAD WEB", "B6 RED WINGS", "B7 BIG HORNS"};
    static const char* tail_labels[] = {"B2 REFERENCE", "T1 GENTLE HOOK", "T2 LIFTING HOOK", "T3 LOW SWISH", "T4 CURL", "T5 LONG SWEEP", "T6 ARROW", "T7 FLEXIBLE"};
    static const int bob[6] = {0, 1, 2, 1, 0, -1};
    const unsigned columns = imp_variants || tail_variants ? 8U : 4U;
    SDL_Surface* sheet = SDL_CreateRGBSurfaceWithFormat(0, (int)columns * 200, 220, 16, SDL_PIXELFORMAT_RGB565);
    assert(sheet != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(sheet);
    assert(renderer != NULL);
    for (unsigned frame = 0U; frame < 72U; frame++) {
        const uint32_t age = 900U + frame * 50U;
        const int offset = bob[age / 120U % 6U];
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 10, 1, COLOR_WORKER,
                  tail_variants  ? "B2 DEMON / TAIL ONLY / REFERENCE + SEVEN FIXED-LENGTH STUDIES / PREVIEW ONLY"
                  : imp_variants ? "DEMONS / B REFERENCE + SEVEN VARIANTS / PREVIEW ONLY"
                                 : "DEMONS / A IS CURRENT GAME ART / B-D PREVIEW ONLY");
        for (unsigned column = 0U; column < columns; column++) {
            const int left = (int)column * 200;
            const unsigned design = tail_variants ? 5U : imp_variants ? column == 0U ? 1U : column + 3U : column;
            const unsigned tail_style = tail_variants ? column : 0U;
            draw_text(renderer, left + 10, 36, 1, COLOR_WORKER, tail_variants ? tail_labels[column] : imp_variants ? imp_labels[column] : labels[column]);
            draw_text(renderer, left + 10, 52, 1, COLOR_BOOTS, "NATIVE       EXACT 4X");
            draw_demon_study(renderer, design, age, left + 30, 136 + offset, tail_style);
            (void)building_clock_sdl_surface_scale(renderer, 4.0f, 4.0f);
            draw_demon_study(renderer, design, age, (left + 128) / 4, 46 + offset, tail_style);
            (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
        }
        building_clock_sdl_surface_present(renderer);
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/demon_%02u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(sheet, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(sheet);
    printf("Demon contact sheet: 72 frames at 50 ms in %s; game art unchanged\n", directory);
}

static void check_selected_demon(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    uint32_t reference[40][40];
    for (unsigned frame = 0U; frame < 12U; frame++) {
        const uint32_t age = 900U + frame * 60U;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_demon_study(renderer, 5U, age, 240, 240, 1U);
        building_clock_sdl_surface_present(renderer);
        for (unsigned row = 0U; row < 40U; row++)
            memcpy(reference[row], (const uint8_t*)canvas->pixels + (210U + row) * (unsigned)canvas->pitch + 220U * sizeof(uint32_t), sizeof(reference[row]));
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_demon_study(renderer, 0U, age, 240, 240, 0U);
        building_clock_sdl_surface_present(renderer);
        for (unsigned row = 0U; row < 40U; row++)
            assert(memcmp(reference[row], (const uint8_t*)canvas->pixels + (210U + row) * (unsigned)canvas->pitch + 220U * sizeof(uint32_t), sizeof(reference[row])) == 0);
    }
    puts("Selected demon matches B2/T1 pixel-for-pixel across all twelve tail frames");
}

int main(int argc, char** argv) {
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    if (argc == 3 && (strcmp(argv[1], "--demon-sheets") == 0 || strcmp(argv[1], "--demon-b-sheets") == 0 || strcmp(argv[1], "--demon-tail-sheets") == 0)) {
        save_demon_sheets(argv[2], strcmp(argv[1], "--demon-b-sheets") == 0, strcmp(argv[1], "--demon-tail-sheets") == 0);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && (strcmp(argv[1], "--angel-sheets") == 0 || strcmp(argv[1], "--angel-b-sheets") == 0 || strcmp(argv[1], "--angel-full-wing-sheets") == 0)) {
        save_angel_sheets(argv[2], strcmp(argv[1], "--angel-b-sheets") == 0, strcmp(argv[1], "--angel-full-wing-sheets") == 0);
        SDL_Quit();
        return 0;
    }
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 480, 480, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    check_selected_angel(renderer, canvas);
    check_selected_demon(renderer, canvas);
    sequence(renderer, canvas, BUILDING_CLOCK_AFTERLIFE_HEAVEN);
    sequence(renderer, canvas, BUILDING_CLOCK_AFTERLIFE_HELL);
    benchmark(renderer);
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    SDL_Quit();
    return 0;
}
