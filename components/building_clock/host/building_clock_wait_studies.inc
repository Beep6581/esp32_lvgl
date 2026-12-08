/* Host-only W7 studies. No waiting policy, reservations or worker state is
 * changed; each alternative is a presentation of the same stationary wait. */
static void draw_wait_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    if (variant == 0U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    building_clock_worker_t* worker = &scene->state.workers[0];
    const unsigned ms = (unsigned)(scene->state.elapsed_ms % 4800U);
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    const bool glance_back = (variant == 1U || variant == 7U) && ms >= 1800U && ms < 3000U;
    const bool gesture = ms >= 1000U && ms < 3400U;
    int front_x = 5, front_y = -5, elbow_x = 4, elbow_y = -7;
    int back_x = -5, back_y = -5, back_elbow_x = -4, back_elbow_y = -7;
    int front_foot = 3, rear_foot = -3, front_lift = 0;
    int lean = 0;
    if (variant == 1U) {
        /* Look along the queue, then back; a pair of small impatient toe taps. */
        front_lift = (ms >= 400U && ms < 560U) || (ms >= 800U && ms < 960U) ? -1 : 0;
        front_x = 3;
        front_y = -8;
        elbow_x = 5;
    } else if (variant == 2U) {
        /* Hands on hips and a slow weight shift; both boots stay planted. */
        front_x = 3;
        back_x = -3;
        front_y = back_y = -6;
        elbow_x = 6;
        back_elbow_x = -6;
        elbow_y = back_elbow_y = -8;
        lean = gesture ? 1 : 0;
    } else if (variant == 3U) {
        /* Fold the arms, with one boot tapping while the route stays blocked. */
        if (gesture) {
            front_x = -1;
            back_x = 2;
            front_y = -8;
            back_y = -7;
            elbow_x = 4;
            back_elbow_x = -4;
            elbow_y = back_elbow_y = -6;
            front_lift = ms / 240U % 2U == 0U ? -1 : 0;
        }
    } else if (variant == 4U) {
        /* Scratch just below the hat brim, not a growing straight arm. */
        if (gesture) {
            front_x = 4;
            front_y = ms / 200U % 2U == 0U ? -14 : -15;
            elbow_x = 6;
            elbow_y = -10;
        }
    } else if (variant == 5U) {
        /* Consult a wristwatch, give its face a small tap, then lower it. */
        if (gesture) {
            front_x = 3;
            front_y = -10;
            elbow_x = 5;
            elbow_y = -6;
            back_x = ms >= 1700U && ms < 2200U ? 2 : -1;
            back_y = -10;
            back_elbow_x = -3;
            back_elbow_y = -7;
        }
    } else if (variant == 6U) {
        /* Pull one arm across the chest for a short shoulder stretch. */
        if (gesture) {
            front_x = -4;
            front_y = -10;
            elbow_x = 1;
            elbow_y = -9;
            back_x = 1;
            back_y = -9;
            back_elbow_x = -5;
            back_elbow_y = -6;
        }
    } else {
        /* A quiet foreman-like wait with the hands behind the back. */
        front_x = back_x = -4;
        front_y = back_y = -5;
        elbow_x = 0;
        back_elbow_x = -5;
        front_foot = 4;
        rear_foot = -2;
    }
    const int body_x = x + direction * lean;
    const building_clock_facing_t facing = worker->facing;
    if (glance_back)
        worker->facing = facing == BUILDING_CLOCK_FACING_RIGHT ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
    worker_study_body(renderer, scene, design, body_x, y);
    worker->facing = facing;
    draw_limb(renderer, body_x - direction, y - 5, x + direction * rear_foot, y, uniform);
    draw_limb(renderer, body_x + direction, y - 5, x + direction * front_foot, y + front_lift, uniform);
    fill_rect(renderer, x + direction * rear_foot - 1, y, 4, 2, COLOR_BOOTS);
    fill_rect(renderer, x + direction * front_foot - 1, y + front_lift, 4, 2, COLOR_BOOTS);
    carry_study_arm(renderer, body_x, y, direction, -2, back_elbow_x, back_elbow_y, back_x, back_y, uniform, sleeve, skin);
    carry_study_arm(renderer, body_x, y, direction, 2, elbow_x, elbow_y, front_x, front_y, uniform, sleeve, skin);
    if (variant == 5U && gesture) {
        fill_rect(renderer, body_x + direction * 3, y - 10, 2, 2, COLOR_BOOTS);
        fill_rect(renderer, body_x + direction * 3, y - 10, 1, 1, COLOR_STEEL);
    }
}

static void test_selected_wait(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_WAIT;
    assert(folded_wait_pose(worker));
    static const unsigned phases[] = {0U, 1000U, 1200U, 1440U, 3399U, 3400U, 4799U};
    for (unsigned cap = 0U; cap < 2U; cap++) {
        worker->incarnation = (uint8_t)cap;
        for (unsigned facing = 0U; facing < 2U; facing++) {
            worker->facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
            for (unsigned phase = 0U; phase < sizeof(phases) / sizeof(phases[0]); phase++) {
                worker->state_elapsed_ms = phases[phase];
                const building_clock_scene_snapshot_t before = scene;
                const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                assert(hash == draw_and_hash(renderer, canvas, &scene));
            }
            worker->state_elapsed_ms = 2000U;
            (void)draw_and_hash(renderer, canvas, &scene);
            const int direction = facing == 0U ? 1 : -1;
            const int x = scene.worker_presentation_positions[0].x - direction;
            const int y = scene.worker_presentation_positions[0].y - 8;
            const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
            const building_clock_draw_color_t skin = cap == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
            assert(row[x] == SDL_MapRGBA(canvas->format, skin.r, skin.g, skin.b, skin.a));
        }
    }
    worker->carried_load_id = 0U;
    assert(!folded_wait_pose(worker));
    worker->carried_load_id = BUILDING_CLOCK_INVALID_ID;
    worker->carried_debris_id = 0U;
    assert(!folded_wait_pose(worker));
    worker->carried_debris_id = BUILDING_CLOCK_INVALID_ID;
    worker->site_activity = BUILDING_CLOCK_UPKEEP_CHECK_TOOLS;
    worker->site_phase = BUILDING_CLOCK_UPKEEP_APPROACH;
    assert(!folded_wait_pose(worker));
    worker->site_activity = BUILDING_CLOCK_UPKEEP_NONE;
    worker->balance.duration_ms = 2500U;
    assert(!folded_wait_pose(worker));
    worker->balance.duration_ms = 0U;
    worker->rope.phase = BUILDING_CLOCK_ROPE_DESCEND;
    assert(!folded_wait_pose(worker));
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    assert(!folded_wait_pose(worker));
    puts("Waiting D: folded hands, both hats/facings, phase boundaries, read-only replay; cargo/tools/ropes/balance preserved");
}

static void save_wait_studies(const char* directory) {
    static const char* labels[8] = {"A CURRENT / REF", "B LOOK + TAP", "C HANDS ON HIPS", "D ARMS FOLDED", "E SCRATCH HAT", "F CHECK WATCH", "G SHOULDER STRETCH", "H HANDS BEHIND"};
    static const char* headings[4] = {"HARD HAT RIGHT", "HARD HAT LEFT", "FLAT CAP RIGHT", "FLAT CAP LEFT"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1184, 1232, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_WAIT;
    for (unsigned frame = 0U; frame < 120U; frame++) {
        const uint32_t ms = frame * 40U;
        scene.state.elapsed_ms = ms;
        worker->state_elapsed_ms = ms;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W7 / WAITING / A ACTUAL REFERENCE + SEVEN HOST-ONLY STUDIES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "NATIVE + EXACT 4X / BOTH HATS AND DIRECTIONS / STATIONARY WAIT / GAMEPLAY UNCHANGED");
        for (unsigned group = 0U; group < 4U; group++)
            draw_text(renderer, 150 + (int)group * 240, 46, 1, COLOR_WORKER, headings[group]);
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 64 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, labels[variant]);
            for (unsigned group = 0U; group < 4U; group++) {
                worker->facing = group % 2U == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    const int x = (174 + (int)group * 240 + (size == 0U ? 0 : 90)) / scale;
                    const int y = (top + 116) / scale;
                    (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                    fill_rect(renderer, x - 17, y + 2, 34, 3, COLOR_STEEL_DARK);
                    scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)x, (int16_t)y};
                    const building_clock_scene_snapshot_t before = scene;
                    draw_wait_study(renderer, &scene, variant, group < 2U ? 0U : 3U);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/wait_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Waiting studies: eight rows, both hats/facings at 1x/4x, 120 frames at 40 ms; scene read-only, gameplay unchanged");
}
