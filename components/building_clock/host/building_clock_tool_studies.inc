/* Host-only W5 proposals. These change the pictured tool, not tool ownership,
 * job selection, maintenance timing or the accepted walking cycle. */
static void study_spanner(building_clock_surface_t* renderer, int x, int y) {
    fill_rect(renderer, x - 1, y - 7, 2, 8, COLOR_STEEL);
    fill_rect(renderer, x - 3, y - 10, 6, 3, COLOR_STEEL);
    fill_rect(renderer, x - 1, y - 10, 2, 2, COLOR_BACKGROUND);
    fill_rect(renderer, x - 2, y + 1, 4, 2, COLOR_STEEL);
}

static void draw_tool_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    if (variant == 0U || variant == 1U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    building_clock_worker_t* worker = &scene->state.workers[0];
    const unsigned frame = worker_frame(scene, worker, 0U);
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    int front_x = 7, front_y = -7, elbow_x = 5, elbow_y = -7;
    int back_x = -5 + (int)(frame % 3U), back_y = -6, back_elbow_x = -4, back_elbow_y = -6;
    if (variant == 3U) {
        draw_limb(renderer, x - direction * 6, y - 17, x + direction * 6, y - 10, COLOR_ROPE);
        fill_rect(renderer, x - direction * 6 - 4, y - 20, 8, 4, COLOR_STEEL);
        fill_rect(renderer, x - direction * 6 - 4, y - 20, 8, 1, COLOR_WORKER);
    } else if (variant == 6U) {
        const int center = x - direction * 5;
        fill_rect(renderer, center - 4, y - 11, 9, 7, COLOR_BOOTS);
        fill_rect(renderer, center - 3, y - 10, 7, 2, COLOR_ROPE);
        fill_rect(renderer, center - 2, y - 15, 2, 6, COLOR_STEEL);
        fill_rect(renderer, center + 2, y - 14, 2, 5, COLOR_LADDER);
        fill_rect(renderer, center - 3, y - 6, 7, 1, COLOR_ROPE);
    }
    const uint8_t activity = worker->site_activity;
    worker->site_activity = BUILDING_CLOCK_UPKEEP_NONE;
    carry_study_body(renderer, scene, design, x, y);
    worker->site_activity = activity;
    if (variant == 2U) {
        draw_toolbox(renderer, x + direction * 6, y - 5, false);
        front_x = 9;
        front_y = -5;
        back_x = 3;
        back_y = -5;
        back_elbow_x = 0;
    } else if (variant == 3U) {
        front_x = 5;
        front_y = -11;
        elbow_y = -8;
    } else if (variant == 4U) {
        study_spanner(renderer, x + direction * 7, y - 5);
        front_y = -6;
    } else if (variant == 5U) {
        draw_toolbox(renderer, x + direction * 7, y, false);
        study_spanner(renderer, x - direction * 6, y - 5);
        back_x = -6;
    } else if (variant == 6U) {
        draw_limb(renderer, x - direction * 5, y - 8, x + direction * 2, y - 10, COLOR_ROPE);
        draw_limb(renderer, x + direction * 2, y - 10, x - direction * 3, y - 4, COLOR_ROPE);
        front_x = 4;
        front_y = -10;
    } else {
        const int center = x + direction * 6;
        fill_rect(renderer, center - 5, y - 10, 11, 6, COLOR_ROPE);
        fill_rect(renderer, center - 4, y - 9, 9, 3, COLOR_BOOTS);
        fill_rect(renderer, center - 2, y - 13, 5, 1, COLOR_ROPE);
        fill_rect(renderer, center - 2, y - 12, 1, 4, COLOR_ROPE);
        fill_rect(renderer, center + 2, y - 12, 1, 4, COLOR_ROPE);
        fill_rect(renderer, center - 3, y - 12, 1, 5, COLOR_STEEL);
        fill_rect(renderer, center + 3, y - 12, 1, 5, COLOR_LADDER);
        fill_rect(renderer, center - 4, y - 13, 3, 2, COLOR_STEEL);
        front_x = 9;
        front_y = -5;
        back_x = 3;
        back_y = -5;
        back_elbow_x = 0;
    }
    carry_study_arm(renderer, x, y, direction, -2, back_elbow_x, back_elbow_y, back_x, back_y, uniform, sleeve, skin);
    carry_study_arm(renderer, x, y, direction, 2, elbow_x, elbow_y, front_x, front_y, uniform, sleeve, skin);
}

static void save_tool_studies(const char* directory) {
    static const char* labels[8] = {"A CURRENT / REF", "B HANDLE GRIP", "C TWO HANDS", "D SHOULDER HAMMER", "E SPANNER", "F BOX + SPANNER", "G SHOULDER BAG", "H OPEN CADDY"};
    static const char* headings[4] = {"HARD HAT RIGHT", "HARD HAT LEFT", "FLAT CAP RIGHT", "FLAT CAP LEFT"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1184, 1232, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    world.navigation.edge_count = 1U;
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->reserved_edge_id = 0U;
    worker->site_activity = BUILDING_CLOCK_UPKEEP_CHECK_TOOLS;
    worker->site_phase = BUILDING_CLOCK_UPKEEP_APPROACH;
    scene.state.upkeep[0].enabled = true;
    scene.state.upkeep[0].owner_worker_id = 0U;
    for (unsigned frame = 0U; frame < 96U; frame++) {
        const uint32_t ms = frame * 30U;
        const int distance = (int)(ms / BUILDING_CLOCK_WALK_MS_PER_UNIT);
        scene.state.elapsed_ms = ms;
        worker->position = (building_clock_point_t){(int16_t)distance, 0};
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W5 / MAINTENANCE TOOL CARRY / A ACTUAL REFERENCE + SEVEN HOST-ONLY STUDIES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "NATIVE + EXACT 4X / BOTH HATS AND DIRECTIONS / SAME WALK CYCLE AND TRANSPORT SPEED");
        for (unsigned group = 0U; group < 4U; group++)
            draw_text(renderer, 150 + (int)group * 240, 46, 1, COLOR_WORKER, headings[group]);
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 64 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, labels[variant]);
            for (unsigned group = 0U; group < 4U; group++) {
                const int direction = group % 2U == 0U ? 1 : -1;
                worker->facing = direction > 0 ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    const int x = (174 + (int)group * 240 + (size == 0U ? 0 : 90)) / scale;
                    const int y = (top + 116) / scale;
                    (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                    fill_rect(renderer, x - 17, y + 2, 34, 3, COLOR_STEEL_DARK);
                    for (int marker = -24; marker < 24; marker += 12) {
                        const int position = marker - direction * (distance % 12);
                        if (position >= -16 && position <= 14)
                            fill_rect(renderer, x + position, y + 2, 2, 1, COLOR_STEEL);
                    }
                    scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)x, (int16_t)y};
                    const building_clock_scene_snapshot_t before = scene;
                    draw_tool_study(renderer, &scene, variant, group < 2U ? 0U : 3U);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/tool_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Tool studies: eight rows, both designs/directions at 1x/4x, 96 frames at 30 ms; scene read-only, gameplay unchanged");
}

static void test_selected_tool(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    world.navigation.edge_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->reserved_edge_id = 0U;
    worker->site_phase = BUILDING_CLOCK_UPKEEP_APPROACH;
    for (unsigned kind = BUILDING_CLOCK_UPKEEP_SWEEP; kind <= BUILDING_CLOCK_UPKEEP_CHECK_TOOLS; kind++) {
        worker->site_activity = (uint8_t)kind;
        assert(toolbox_handle_carry(worker));
        for (unsigned cap = 0U; cap < 2U; cap++) {
            worker->incarnation = (uint8_t)cap;
            for (unsigned facing = 0U; facing < 2U; facing++) {
                worker->facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                for (int distance = 0; distance < 24; distance++) {
                    worker->position.x = (int16_t)distance;
                    const building_clock_scene_snapshot_t before = scene;
                    const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    assert(hash == draw_and_hash(renderer, canvas, &scene));
                }
            }
        }
    }
    worker->site_phase = BUILDING_CLOCK_UPKEEP_FETCH;
    assert(!toolbox_handle_carry(worker));
    worker->site_phase = BUILDING_CLOCK_UPKEEP_APPROACH;
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    assert(!toolbox_handle_carry(worker));
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->balance.duration_ms = 2500U;
    assert(!toolbox_handle_carry(worker));
    worker->balance.duration_ms = 0U;
    worker->site_activity = BUILDING_CLOCK_UPKEEP_NONE;
    assert(!toolbox_handle_carry(worker));
    puts("Tool B: all three upkeep kits, both hats/facings, read-only replay; pickup/climb/interrupt poses preserved");
}
