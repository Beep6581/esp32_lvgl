/* Host-only W4 poses: one real carried-debris slot, alternative presentation.
 * No additional sacks, recovery inventory or worker behavior are created. */
static void draw_study_sack(building_clock_surface_t* renderer, int x, int y, bool horizontal) {
    const building_clock_draw_color_t cloth = {165, 116, 65, 255}, shade = {105, 70, 43, 255};
    if (horizontal) {
        fill_rect(renderer, x - 6, y - 4, 12, 5, cloth);
        fill_rect(renderer, x - 4, y - 5, 8, 1, cloth);
        fill_rect(renderer, x - 4, y + 1, 8, 1, shade);
        fill_rect(renderer, x + 5, y - 3, 3, 3, COLOR_ROPE);
        fill_rect(renderer, x + 5, y - 4, 1, 5, COLOR_WORKER);
        fill_rect(renderer, x - 3, y - 2, 1, 3, COLOR_LADDER);
        fill_rect(renderer, x + 1, y - 3, 1, 3, COLOR_ROPE);
        return;
    }
    draw_sling_sack(renderer, x, y);
}

static void draw_sack_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    if (variant == 0U || variant == 4U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    building_clock_worker_t* worker = &scene->state.workers[0];
    const uint8_t debris = worker->carried_debris_id;
    const unsigned frame = worker_frame(scene, worker, 0U);
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    const int bob = frame % 4U == 1U ? -1 : 0;
    int sx = x + direction * 6, sy = y - 5 + bob;
    int front_x = 8, front_y = -7 + bob, elbow_x = 5, elbow_y = -7;
    int back_x = 4, back_y = -6 + bob, back_elbow_x = 0, back_elbow_y = -6;
    bool behind = false;
    if (variant == 2U) {
        sx = x - direction * 4;
        sy = y - 12 + bob;
        behind = true;
        front_x = 0;
        front_y = -12 + bob;
        elbow_x = 4;
        elbow_y = -11;
        back_x = -5 + (int)(frame % 3U);
        back_y = -6;
        back_elbow_x = -4;
    } else if (variant == 3U) {
        sx = x + direction * (7 + (frame < 4U ? 1 : 0));
        sy = y - 1 + bob;
        front_x = (sx - x) * direction;
        front_y = sy - y - 6;
        elbow_x = 5;
        elbow_y = -6;
        back_x = -5 + (int)(frame % 3U);
        back_y = -6;
        back_elbow_x = -4;
    } else if (variant == 4U) {
        sx = x - direction * 5;
        sy = y - 4 + bob;
        behind = true;
        front_x = 4;
        front_y = -10;
        back_x = -5 + (int)(frame % 3U);
        back_y = -6;
        back_elbow_x = -4;
    } else if (variant == 5U) {
        sy = y - 6 + bob;
        front_x = 10;
        front_y = -6 + bob;
        back_x = 2;
        back_y = -5 + bob;
    } else if (variant == 6U) {
        sx = x + direction * 5;
        sy = y - 2;
        front_x = 8;
        front_y = -4;
        elbow_y = -5;
        back_x = 2;
        back_y = -4;
        back_elbow_y = -5;
    } else if (variant == 7U) {
        sx = x;
        sy = y - 20;
        front_x = 4;
        front_y = -19 + bob;
        elbow_x = 7;
        elbow_y = -13;
        back_x = -5 + (int)(frame % 3U);
        back_y = -6;
        back_elbow_x = -4;
    }
    if (behind)
        draw_study_sack(renderer, sx, sy, false);
    /* Omit only the original sack/arms; retain the accepted body/walk cycle. */
    worker->carried_debris_id = BUILDING_CLOCK_INVALID_ID;
    carry_study_body(renderer, scene, design, x, y);
    worker->carried_debris_id = debris;
    if (!behind)
        draw_study_sack(renderer, sx, sy, variant == 5U);
    if (variant == 4U) {
        draw_limb(renderer, x - direction * 5, y - 7, x + direction * 3, y - 10, COLOR_ROPE);
        draw_limb(renderer, x + direction * 3, y - 10, x - direction * 3, y - 4, COLOR_ROPE);
    }
    carry_study_arm(renderer, x, y, direction, -2, back_elbow_x, back_elbow_y, back_x, back_y, uniform, sleeve, skin);
    carry_study_arm(renderer, x, y, direction, 2, elbow_x, elbow_y, front_x, front_y, uniform, sleeve, skin);
}

static void save_sack_studies(const char* directory) {
    static const char* labels[8] = {"A CURRENT / REF", "B TWO HANDS", "C SHOULDER", "D HIP GRIP", "E SLING", "F HORIZONTAL", "G HEAVY LOAD", "H HEAD BALANCE"};
    static const char* headings[4] = {"HARD HAT RIGHT", "HARD HAT LEFT", "FLAT CAP RIGHT", "FLAT CAP LEFT"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1184, 1376, 16, SDL_PIXELFORMAT_RGB565);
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
    worker->carried_debris_id = 0U;
    scene.state.debris[0] = (building_clock_debris_t){.status = BUILDING_CLOCK_DEBRIS_CARRIED, .reserved_worker_id = 0U};
    for (unsigned frame = 0U; frame < 96U; frame++) {
        const uint32_t ms = frame * 30U;
        const int distance = (int)(ms / BUILDING_CLOCK_WALK_MS_PER_UNIT);
        scene.state.elapsed_ms = ms;
        worker->position = (building_clock_point_t){(int16_t)distance, 0};
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W4 / RUBBLE SACKS / A ACTUAL REFERENCE + SEVEN HOST-ONLY STUDIES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "NATIVE + EXACT 4X / BOTH HATS AND DIRECTIONS / SAME WALK CYCLE AND TRANSPORT SPEED");
        for (unsigned group = 0U; group < 4U; group++)
            draw_text(renderer, 150 + (int)group * 240, 46, 1, COLOR_WORKER, headings[group]);
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 64 + (int)variant * 160;
            draw_text(renderer, 8, top + 72, 1, COLOR_WORKER, labels[variant]);
            for (unsigned group = 0U; group < 4U; group++) {
                const int direction = group % 2U == 0U ? 1 : -1;
                worker->facing = direction > 0 ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    const int x = (174 + (int)group * 240 + (size == 0U ? 0 : 90)) / scale;
                    const int y = (top + 136) / scale;
                    (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                    fill_rect(renderer, x - 17, y + 2, 34, 3, COLOR_STEEL_DARK);
                    for (int marker = -24; marker < 24; marker += 12) {
                        const int position = marker - direction * (distance % 12);
                        if (position >= -16 && position <= 14)
                            fill_rect(renderer, x + position, y + 2, 2, 1, COLOR_STEEL);
                    }
                    scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)x, (int16_t)y};
                    const building_clock_scene_snapshot_t before = scene;
                    draw_sack_study(renderer, &scene, variant, group < 2U ? 0U : 3U);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/sack_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Sack studies: eight rows, both designs/directions at 1x/4x, 96 frames at 30 ms; scene read-only, gameplay unchanged");
}

static void test_selected_sack(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    world.navigation.edge_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->reserved_edge_id = 0U;
    worker->carried_debris_id = 0U;
    scene.state.debris[0] = (building_clock_debris_t){.status = BUILDING_CLOCK_DEBRIS_CARRIED, .reserved_worker_id = 0U};
    assert(slung_debris(&scene, 0U));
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
            const int direction = facing == 0U ? 1 : -1;
            const building_clock_point_t origin = {150, 200}, target = {160, 240};
            const building_clock_point_t start = sling_drop_position(origin, direction, target, 0U);
            assert(start.x == origin.x - direction * 5 && start.y == origin.y - 4);
            const building_clock_point_t end = sling_drop_position(origin, direction, target, 1000U);
            assert(end.x == target.x && end.y == target.y);
            for (unsigned progress = 0U; progress < 1000U; progress++) {
                const building_clock_point_t a = sling_drop_position(origin, direction, target, progress);
                const building_clock_point_t b = sling_drop_position(origin, direction, target, progress + 1U);
                assert(abs(a.x - b.x) <= 1 && abs(a.y - b.y) <= 1);
            }
        }
    }
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    assert(slung_debris(&scene, 0U));
    worker->state = BUILDING_CLOCK_WORKER_FINISH_JOB;
    assert(!slung_debris(&scene, 0U));
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->balance.duration_ms = 2500U;
    assert(!slung_debris(&scene, 0U));
    worker->balance.duration_ms = 0U;
    worker->rope.phase = BUILDING_CLOCK_ROPE_DESCEND;
    assert(!slung_debris(&scene, 0U));
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    scene.state.debris[0].reserved_worker_id = BUILDING_CLOCK_INVALID_ID;
    assert(!slung_debris(&scene, 0U));
    puts("Sack E: ownership, hats/facings, replay, free ladder grips and continuous bay handoff passed");
}
