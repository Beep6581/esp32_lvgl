/* Host-only art studies. No simulation or production artwork is changed. */
static void tea_cup(building_clock_surface_t* renderer, int x, int y, int direction, bool large, bool tilted) {
    const building_clock_draw_color_t enamel = {219, 224, 206, 255};
    const int width = large ? 6 : 4, height = large ? 5 : 4;
    fill_rect(renderer, x - width / 2, y - height, width, height, enamel);
    fill_rect(renderer, x - width / 2, y - height, width, 1, COLOR_STEEL);
    fill_rect(renderer, x + direction * (width / 2 + 1), y - height + 1, 1, height - 2, enamel);
    if (tilted)
        fill_rect(renderer, x - direction * (width / 2 + 1), y - height, 1, 2, enamel);
}

static void tea_steam(building_clock_surface_t* renderer, int x, int y, uint32_t ms, unsigned strength) {
    const building_clock_draw_color_t steam = {137, 151, 164, 255};
    for (unsigned puff = 0U; puff < strength; puff++) {
        const unsigned age = (ms + puff * 230U) % 950U;
        if (age > 750U)
            continue;
        const int drift = (int)((age / 180U + puff) % 3U) - 1;
        fill_rect(renderer, x + drift + (int)puff % 2, y - (int)age / 140, 1, age < 300U ? 2 : 1, steam);
    }
}

/* Reuse the accepted worker head, torso and boots, omitting only the original
 * arms so the studies can supply their own gestures without stretch/overpaint.
 * Clip coordinates are physical; the artwork stays on the logical pixel grid. */
static void tea_worker_body(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, int x, int y) {
    const building_clock_draw_rect_t original_clip = renderer->clip;
    const int scale = (int)renderer->scale;
    const building_clock_draw_rect_t parts[] = {{x - 9, y - 23, 19, 13}, {x - 3, y - 10, 7, 7}, {x - 9, y - 3, 19, 6}};
    for (unsigned part = 0U; part < sizeof(parts) / sizeof(parts[0]); part++) {
        renderer->clip = (building_clock_draw_rect_t){parts[part].x * scale, parts[part].y * scale, parts[part].w * scale, parts[part].h * scale};
        draw_worker(renderer, scene, 0U, false);
    }
    renderer->clip = original_clip;
}

static void tea_arm(building_clock_surface_t* renderer, int x, int y, int direction, bool front, int elbow_x, int elbow_y, int hand_x, int hand_y) {
    const building_clock_draw_color_t uniform = {92, 104, 191, 255};
    const int shoulder = front ? 2 : -2;
    draw_limb(renderer, x + direction * shoulder, y - 9, x + direction * elbow_x, y + elbow_y, uniform);
    draw_limb(renderer, x + direction * elbow_x, y + elbow_y, x + direction * hand_x, y + hand_y, COLOR_WORKER);
    fill_rect(renderer, x + direction * hand_x, y + hand_y, 2, 2, COLOR_SKIN);
}

static void draw_tea_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, uint32_t ms, int x, int y, int direction) {
    building_clock_worker_t* worker = &scene->state.workers[0];
    worker->position = (building_clock_point_t){(int16_t)x, (int16_t)y};
    scene->worker_presentation_positions[0] = worker->position;
    worker->facing = direction > 0 ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
    worker->site_elapsed_ms = (uint16_t)ms;
    scene->state.elapsed_ms = ms;
    if (variant == 0U) {
        worker->state = BUILDING_CLOCK_WORKER_DRINK;
        worker->site_activity = BUILDING_CLOCK_UPKEEP_TEA;
        worker->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
        draw_worker(renderer, scene, 0U, false);
        return;
    }
    worker->state = BUILDING_CLOCK_WORKER_IDLE;
    worker->site_activity = BUILDING_CLOCK_UPKEEP_NONE;
    tea_worker_body(renderer, scene, x, y);
    if (variant == 1U || variant == 5U || variant == 7U) {
        const unsigned selected = variant == 1U ? 0U : variant == 5U ? 1U : 2U;
        draw_tea_gesture(renderer, x, y, direction, ms, selected, (building_clock_draw_color_t){92, 104, 191, 255}, COLOR_WORKER, COLOR_SKIN);
        return;
    }

    const bool sipping = ms >= 1600U && ms < 3300U;
    int cup_x = 6, cup_y = -5;
    bool large = false, tilted = false;
    int elbow_x = 5, elbow_y = -7, hand_x = 6, hand_y = -5;
    int other_x = -5, other_y = -6;
    if (ms >= 1000U && ms < 1600U)
        cup_y -= (int)(ms - 1000U) * 3 / 600;
    else if (sipping)
        cup_y = -8;
    else if (ms >= 3300U && ms < 3900U)
        cup_y = -8 + (int)(ms - 3300U) * 3 / 600;
    hand_y = cup_y;

    if (variant == 2U) {
        /* Both hands cradle the mug, then bring it to the mouth together. */
        cup_x = 5;
        other_x = 3;
        other_y = cup_y;
        hand_x = 7;
    } else if (variant == 3U) {
        /* Saucer stays level in the other hand while the cup rises. */
        other_x = 3;
        other_y = -6;
        fill_rect(renderer, x + direction * 3 - 4, y - 4, 9, 1, COLOR_WORKER);
        tilted = sipping;
    } else if (variant == 4U) {
        /* Pour into an actual cup before lifting it; return flask to bench. */
        if (ms < 1000U) {
            cup_y = -5;
            other_x = 5;
            other_y = -5;
            elbow_x = 4;
            elbow_y = -12;
            hand_x = 7;
            hand_y = -13;
            fill_rect(renderer, x + direction * 8 - 3, y - 15, 7, 3, COLOR_STEEL);
            fill_rect(renderer, x + direction * 6, y - 12, 1, 4, COLOR_ROPE);
        } else {
            fill_rect(renderer, x - direction * 12 - 2, y - 7, 4, 7, COLOR_STEEL);
            fill_rect(renderer, x - direction * 12 - 1, y - 8, 2, 1, COLOR_WORKER);
        }
        tilted = sipping;
    } else if (variant == 6U) {
        /* A larger workman's enamel mug, supported from underneath. */
        large = true;
        cup_x = 7;
        other_x = 4;
        other_y = cup_y + 1;
        hand_x = 9;
        tilted = sipping;
    }
    tea_arm(renderer, x, y, direction, false, other_x < 0 ? -4 : 0, -6, other_x, other_y);
    tea_arm(renderer, x, y, direction, true, elbow_x, elbow_y, hand_x, hand_y);
    tea_cup(renderer, x + direction * cup_x, y + cup_y, direction, large, tilted);
    tea_steam(renderer, x + direction * cup_x, y + cup_y - (large ? 6 : 5), ms, variant == 7U ? 3U : 2U);
}

static void save_tea_studies(const char* directory) {
    static const char* labels[8] = {"A CURRENT / REF", "B QUIET SIP", "C TWO HANDS", "D CUP + SAUCER", "E THERMOS POUR", "F STIR + BLOW", "G BIG ENAMEL MUG", "H TOO HOT!"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1000, 1232, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    for (unsigned frame = 0U; frame < 120U; frame++) {
        const uint32_t ms = frame * 50U;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "Q7 / TEA BREAK / A CURRENT REFERENCE + SEVEN HOST-ONLY STUDIES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "NATIVE PIXELS + EXACT 4X / SIX-SECOND LOOP / BOTH FACINGS");
        draw_text(renderer, 170, 44, 1, COLOR_WORKER, "RIGHT 1X");
        draw_text(renderer, 330, 44, 1, COLOR_WORKER, "RIGHT 4X");
        draw_text(renderer, 610, 44, 1, COLOR_WORKER, "LEFT 1X");
        draw_text(renderer, 770, 44, 1, COLOR_WORKER, "LEFT 4X");
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 64 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, labels[variant]);
            for (unsigned facing = 0U; facing < 2U; facing++) {
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    const int x = ((facing == 0U ? 0 : 440) + (size == 0U ? 196 : 368)) / scale;
                    const int y = (top + 116) / scale;
                    (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                    fill_rect(renderer, x - 22, y + 2, 44, 2, COLOR_STEEL_DARK);
                    draw_tea_study(renderer, &scene, variant, ms, x, y, facing == 0U ? 1 : -1);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        building_clock_sdl_surface_present(renderer);
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/tea_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Tea studies: 8 rows, current reference first, both facings, 1x/4x, 120 frames at 50 ms; no gameplay changes");
}

static void save_selected_tea(const char* directory) {
    static const char* labels[3] = {"B QUIET SIP", "F STIR + BLOW", "H TOO HOT!"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1000, 512, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    for (unsigned frame = 0U; frame < 80U; frame++) {
        const uint32_t ms = frame * 50U;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "Q7 / SELECTED B + F + H / ACTUAL SHARED GAME RENDERER");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "RIGHT 1X + 4X / LEFT 1X + 4X / EXISTING 3.4-SECOND SOLO BREAK");
        for (unsigned variant = 0U; variant < 3U; variant++) {
            const int top = 64 + (int)variant * 144;
            world.replay.root_seed = variant;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, labels[variant]);
            for (unsigned facing = 0U; facing < 2U; facing++) {
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    const int x = ((facing == 0U ? 0 : 440) + (size == 0U ? 196 : 368)) / scale;
                    const int y = (top + 116) / scale;
                    building_clock_worker_t* w = &scene.state.workers[0];
                    w->state = ms < 3400U ? BUILDING_CLOCK_WORKER_DRINK : BUILDING_CLOCK_WORKER_IDLE;
                    w->site_activity = ms < 3400U ? BUILDING_CLOCK_UPKEEP_TEA : BUILDING_CLOCK_UPKEEP_NONE;
                    w->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
                    w->site_elapsed_ms = (uint16_t)ms;
                    w->facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                    w->position = (building_clock_point_t){(int16_t)x, (int16_t)y};
                    scene.worker_presentation_positions[0] = w->position;
                    scene.state.elapsed_ms = ms;
                    (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                    fill_rect(renderer, x - 22, y + 2, 44, 2, COLOR_STEEL_DARK);
                    draw_worker(renderer, &scene, 0U, false);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/selected_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
}

static void test_selected_tea(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    building_clock_worker_t* w = &scene.state.workers[0];
    w->state = BUILDING_CLOCK_WORKER_DRINK;
    w->site_activity = BUILDING_CLOCK_UPKEEP_TEA;
    w->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
    scene.state.worker_count = 1U;
    uint32_t hashes[3];
    for (unsigned variant = 0U; variant < 3U; variant++) {
        world.replay.root_seed = variant;
        for (uint32_t ms = 0U; ms <= 4200U; ms++) {
            scene.state.elapsed_ms = ms;
            w->site_elapsed_ms = (uint16_t)ms;
            assert(tea_variant(&scene, 0U) == variant);
            /* A later break, sampled between simulation ticks, keeps its own
             * selection as both semantic clocks advance together. */
            scene.state.elapsed_ms += 100000U;
            assert(tea_variant(&scene, 0U) == (variant + 2U) % 3U);
        }
        for (unsigned facing = 0U; facing < 2U; facing++) {
            w->facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
            for (uint32_t ms = 0U; ms < 4200U; ms += 100U) {
                scene.state.elapsed_ms = ms;
                w->site_elapsed_ms = (uint16_t)ms;
                const building_clock_scene_snapshot_t before = scene;
                const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                assert(hash == draw_and_hash(renderer, canvas, &scene));
            }
        }
        scene.state.elapsed_ms = 1800U;
        w->site_elapsed_ms = 1800U;
        hashes[variant] = draw_and_hash(renderer, canvas, &scene);
    }
    assert(hashes[0] != hashes[1] && hashes[1] != hashes[2] && hashes[0] != hashes[2]);
    /* No retained cup/steam after useful work interrupts the activity. */
    w->state = BUILDING_CLOCK_WORKER_INSPECT;
    w->site_activity = BUILDING_CLOCK_UPKEEP_NONE;
    const uint32_t interrupted = draw_and_hash(renderer, canvas, &scene);
    w->site_elapsed_ms = 0U;
    assert(interrupted == draw_and_hash(renderer, canvas, &scene));
    puts("Tea B/F/H: stable per-break selection, distinct gestures, read-only replay and interruption passed");
}
