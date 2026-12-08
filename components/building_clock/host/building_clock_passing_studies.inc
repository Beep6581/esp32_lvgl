/* Host-only W6 gestures over an actual simulated broad-platform crossing.
 * Routes, speed, depth lanes and draw order are the same in every row. */
static void prepare_passing_study(building_clock_world_t* world, building_clock_simulation_t* simulation) {
    memset(world, 0, sizeof(*world));
    world->platform_count = 1U;
    world->platforms[0] = (building_clock_platform_t){.x_start = 40, .x_end = 440, .surface_y = 150};
    world->navigation.node_count = 2U;
    world->navigation.edge_count = 1U;
    world->navigation.edges[0] = (building_clock_nav_edge_t){.from_node_id = 0U,
                                                             .to_node_id = 1U,
                                                             .kind = BUILDING_CLOCK_NAV_EDGE_WALK,
                                                             .source_kind = BUILDING_CLOCK_NAV_SOURCE_PLATFORM,
                                                             .traversal_cost = 96U,
                                                             .capacity = BUILDING_CLOCK_MAX_WORKERS,
                                                             .flags = BUILDING_CLOCK_NAV_EDGE_BIDIRECTIONAL,
                                                             .temp_attachment_set_id = BUILDING_CLOCK_INVALID_ID};
    world->worker_spawn_count = 2U;
    for (uint8_t id = 0U; id < 2U; id++) {
        const building_clock_point_t position = {(int16_t)(192 + id * 96), 150};
        world->navigation.nodes[id] = (building_clock_nav_node_t){.kind = BUILDING_CLOCK_NAV_NODE_PLATFORM_ENDPOINT, .source_kind = BUILDING_CLOCK_NAV_SOURCE_PLATFORM, .position = position};
        world->worker_spawns[id] = (building_clock_worker_spawn_t){.position = position, .nav_node_id = id};
    }
    assert(building_clock_simulation_init(simulation, world, 2U) == BUILDING_CLOCK_SIMULATION_OK);
    /* Fixture-specific skills give each actor its own opposite-end inspection
     * instead of letting the scheduler choose a job at its current position. */
    for (uint8_t id = 0U; id < 2U; id++) {
        const uint16_t skill = id == 0U ? BUILDING_CLOCK_WORKER_CAN_BUILD : BUILDING_CLOCK_WORKER_CAN_INSPECT;
        simulation->state.workers[id].capabilities = skill;
        const building_clock_simple_job_spec_t job = {.kind = BUILDING_CLOCK_JOB_INSPECT, .target_node_id = (uint8_t)(1U - id), .required_worker_capabilities = skill, .action_duration_ms = 500U};
        assert(building_clock_simulation_add_job(simulation, world, &job, NULL) == BUILDING_CLOCK_SIMULATION_OK);
    }
}

static void test_selected_passing(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    building_clock_scene_snapshot_t scene;
    prepare_passing_study(&world, &simulation);
    bool seen = false, crossed = false;
    for (unsigned step = 0U; step < 30U; step++) {
        assert(building_clock_simulation_step(&simulation, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(building_clock_scene_capture(&world, &simulation, &scene) == BUILDING_CLOCK_SCENE_OK);
        crossed |= scene.state.workers[0].position.x > scene.state.workers[1].position.x;
        if (scene.state.workers[0].passing_side == 0)
            continue;
        seen = true;
        for (unsigned cap = 0U; cap < 2U; cap++) {
            scene.state.workers[0].incarnation = (uint8_t)cap;
            for (unsigned facing = 0U; facing < 2U; facing++) {
                scene.state.workers[0].facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                const building_clock_scene_snapshot_t before = scene;
                const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                assert(hash == draw_and_hash(renderer, canvas, &scene));
                const int direction = facing == 0U ? 1 : -1;
                const int x = scene.worker_presentation_positions[0].x + direction * 2;
                const int y = scene.worker_presentation_positions[0].y - 7;
                const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
                const building_clock_draw_color_t skin = cap == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
                assert(row[x] == SDL_MapRGBA(canvas->format, skin.r, skin.g, skin.b, skin.a));
            }
        }
    }
    assert(seen && crossed);
    puts("Passing B: tucked hands, both hats/facings, real crossing, read-only deterministic rendering");
}

static void draw_passing_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, uint8_t id, unsigned variant) {
    const building_clock_worker_t* actor = &scene->state.workers[id];
    if (variant == 0U || actor->passing_side == 0) {
        draw_worker(renderer, scene, id, false);
        return;
    }
    const int x = scene->worker_presentation_positions[id].x, y = scene->worker_presentation_positions[id].y;
    const int direction = actor->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int other_x = scene->worker_presentation_positions[1U - id].x;
    const bool approaching = (other_x - x) * direction > 0;
    const unsigned design = id == 0U ? 0U : 3U;
    const building_clock_draw_color_t uniform = id == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = id == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = id == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    /* The existing draw fixture targets slot zero. Temporarily lend it this
     * actor, then restore both slot and pose; simulation data is never edited. */
    const building_clock_worker_t saved_worker = scene->state.workers[0];
    const building_clock_point_t saved_position = scene->worker_presentation_positions[0];
    scene->state.workers[0] = *actor;
    scene->worker_presentation_positions[0] = (building_clock_point_t){(int16_t)x, (int16_t)y};
    if (variant == 7U && !approaching)
        scene->state.workers[0].facing = direction > 0 ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
    carry_study_body(renderer, scene, design, x, y);
    scene->state.workers[0] = saved_worker;
    scene->worker_presentation_positions[0] = saved_position;
    int front_x = 2, front_y = -7, elbow_x = 3, elbow_y = -8;
    int back_x = -2, back_y = -7, back_elbow_x = -3, back_elbow_y = -8;
    if (variant == 2U) {
        front_x = 6;
        front_y = approaching ? -15 : -12;
        elbow_x = 5;
        elbow_y = -10;
    } else if (variant == 3U) {
        front_x = 3;
        front_y = approaching ? -16 : -10;
        elbow_x = 6;
        elbow_y = -11;
    } else if (variant == 4U) {
        front_x = 7;
        front_y = -9;
        elbow_x = 4;
        elbow_y = -7;
    } else if (variant == 5U) {
        front_x = -2;
        front_y = -7;
        elbow_x = 4;
        elbow_y = -6;
        back_x = 2;
        back_y = -8;
        back_elbow_x = -4;
        back_elbow_y = -6;
    } else if (variant == 6U) {
        front_x = 6;
        front_y = -11;
        elbow_x = 4;
        elbow_y = -7;
        back_x = -6;
        back_y = -11;
        back_elbow_x = -4;
        back_elbow_y = -7;
    } else if (variant == 7U) {
        front_x = approaching ? 4 : -5;
        front_y = -10;
        elbow_x = 2;
        elbow_y = -8;
    }
    carry_study_arm(renderer, x, y, direction, -2, back_elbow_x, back_elbow_y, back_x, back_y, uniform, sleeve, skin);
    carry_study_arm(renderer, x, y, direction, 2, elbow_x, elbow_y, front_x, front_y, uniform, sleeve, skin);
}

static void save_passing_studies(const char* directory) {
    static const char* labels[8] = {"A CURRENT / REF", "B TUCK ELBOWS", "C LITTLE WAVE", "D TIP THE HAT", "E PALM OFFER", "F ARMS IN", "G OPEN PALMS", "H LOOK BACK"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1344, 1232, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    building_clock_scene_snapshot_t previous, current, scene;
    prepare_passing_study(&world, &simulation);
    assert(building_clock_scene_capture(&world, &simulation, &current) == BUILDING_CLOCK_SCENE_OK);
    previous = current;
    bool passed = false, passing_seen = false;
    for (unsigned frame = 0U; frame < 48U; frame++) {
        const uint64_t ms = frame * 30U;
        while (current.state.elapsed_ms < ms) {
            previous = current;
            assert(building_clock_simulation_step(&simulation, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS).status == BUILDING_CLOCK_SIMULATION_OK);
            assert(building_clock_scene_capture(&world, &simulation, &current) == BUILDING_CLOCK_SCENE_OK);
            passing_seen |= current.state.workers[0].passing_side != 0;
            passed |= current.state.workers[0].position.x > current.state.workers[1].position.x;
        }
        building_clock_scene_interpolate(&previous, &current, ms, &scene);
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W6 / PASSING COLLEAGUES / A ACTUAL REFERENCE + SEVEN HOST-ONLY GESTURES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "SAME REAL SIMULATION CROSSING IN EVERY ROW / NATIVE + EXACT 4X / SHORT BLANK BETWEEN TAKES");
        draw_text(renderer, 152, 46, 1, COLOR_WORKER, "HARD HAT -> <- FLAT CAP");
        draw_text(renderer, 760, 46, 1, COLOR_WORKER, "FLAT CAP -> <- HARD HAT");
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 64 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, labels[variant]);
            for (unsigned group = 0U; group < 2U; group++) {
                const int mirror = group == 0U ? 1 : -1;
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    const int center = ((group == 0U ? 0 : 608) + (size == 0U ? 190 : 480)) / scale;
                    const int baseline = (top + 116) / scale;
                    (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                    fill_rect(renderer, center - 56, baseline + 2, 112, 3, COLOR_STEEL_DARK);
                    if (ms < 1110U) {
                        const building_clock_scene_snapshot_t before = scene;
                        for (uint8_t id = 0U; id < 2U; id++) {
                            scene.worker_presentation_positions[id].x = (int16_t)(center + mirror * (before.worker_presentation_positions[id].x - 240));
                            scene.worker_presentation_positions[id].y = (int16_t)(baseline + before.worker_presentation_positions[id].y - 150);
                            if (mirror < 0)
                                scene.state.workers[id].facing = before.state.workers[id].facing == BUILDING_CLOCK_FACING_RIGHT ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
                        }
                        const building_clock_scene_snapshot_t posed = scene;
                        for (int lane = -1; lane <= 1; lane++) {
                            for (uint8_t id = 0U; id < 2U; id++) {
                                if (scene.state.workers[id].passing_side == lane)
                                    draw_passing_study(renderer, &scene, id, variant);
                            }
                        }
                        assert(memcmp(&posed, &scene, sizeof(scene)) == 0);
                        scene = before;
                    }
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/passing_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    assert(passed && passing_seen);
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Passing studies: eight rows over the same simulated crossing; original routes/depth/cadence, read-only rendering");
}
