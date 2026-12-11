/* Host-only W10 choices over one real section build. Full snapshots preserve
 * the exact installed-brick prefix, ownership and interruption boundaries. */
enum { PLACEMENT_STUDY_FRAMES = 120 };

static unsigned record_placement_study(building_clock_world_t* world, building_clock_scene_snapshot_t frames[PLACEMENT_STUDY_FRAMES], uint8_t* actor) {
    static building_clock_simulation_t simulation;
    unsigned count = 0U;
    uint8_t job_id = BUILDING_CLOCK_INVALID_ID;
    const building_clock_world_selection_result_t selection = building_clock_select_world(world, DEFAULT_SEED, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(selection.status <= BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK);
    for (unsigned step = 0U; step < 1800U; step++) {
        assert(building_clock_simulation_step(&simulation, world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        if (count == 0U) {
            for (uint8_t id = 0U; id < simulation.state.worker_count; id++) {
                const building_clock_worker_t* worker = &simulation.state.workers[id];
                if (worker->rope.phase == BUILDING_CLOCK_ROPE_WORK && worker->current_job_id < BUILDING_CLOCK_MAX_JOBS &&
                    simulation.state.jobs[worker->current_job_id].kind == BUILDING_CLOCK_JOB_PLACE_SECTION) {
                    *actor = id;
                    job_id = worker->current_job_id;
                    break;
                }
            }
            if (job_id == BUILDING_CLOCK_INVALID_ID)
                continue;
        }
        assert(building_clock_scene_capture(world, &simulation, &frames[count]) == BUILDING_CLOCK_SCENE_OK);
        count++;
        const building_clock_worker_t* worker = &simulation.state.workers[*actor];
        if (worker->current_job_id != job_id || simulation.state.jobs[job_id].kind != BUILDING_CLOCK_JOB_PLACE_SECTION || count == PLACEMENT_STUDY_FRAMES)
            break;
    }
    assert(count >= 4U);
    printf("W10: real worker %u, job %u, start=%" PRIu64 " ms, %u snapshots at 50 ms; fixture storage=%zu B (host only)\n", *actor, job_id, frames[0].state.elapsed_ms, count,
           sizeof(*frames) * PLACEMENT_STUDY_FRAMES);
    return count;
}

static unsigned select_placement_action(const building_clock_scene_snapshot_t* frames, unsigned count, uint8_t actor, uint32_t* duration_ms) {
    unsigned selected = 0U, active = 0U, other_run = 0U, longest_other = 0U;
    int longest_reach = -1;
    for (unsigned frame = 0U; frame < count; frame++) {
        const building_clock_scene_snapshot_t* scene = &frames[frame];
        const building_clock_worker_t* worker = &scene->state.workers[actor];
        const building_clock_job_t* job = worker->current_job_id < BUILDING_CLOCK_MAX_JOBS ? &scene->state.jobs[worker->current_job_id] : NULL;
        if (worker->rope.phase != BUILDING_CLOCK_ROPE_WORK || worker->state != BUILDING_CLOCK_WORKER_HAMMER || job == NULL || job->kind != BUILDING_CLOCK_JOB_PLACE_SECTION) {
            other_run++;
            if (other_run > longest_other)
                longest_other = other_run;
            continue;
        }
        active++;
        other_run = 0U;
        const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
        /* Compare an ordinary hand-height placement, not the most extreme
         * below-the-boots reach allowed by the current work-position model. */
        const int target_dx = worker->rope.work_position.x - worker->position.x;
        const int target_dy = worker->rope.work_position.y - 8 - worker->position.y;
        if (abs(target_dx) > 10 || target_dy < -16 || target_dy > -4)
            continue;
        const int dx = worker->rope.work_position.x - (worker->position.x + direction * 6);
        const int dy = worker->rope.work_position.y - worker->position.y;
        const int reach = dx * dx + dy * dy;
        if (reach <= longest_reach)
            continue;
        longest_reach = reach;
        selected = frame;
        const uint8_t digit = job->subject.digit_id;
        const building_clock_digit_structure_t* structure = &scene->state.digits[digit].incoming;
        building_clock_rect_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
        const uint8_t bricks_count =
            building_clock_section_visible_bricks(scene->world->digit_work_areas[digit].envelope, structure->numeral, structure->sections[job->subject.section_id].kind, bricks);
        assert(bricks_count > 0U);
        *duration_ms = job->action_duration_ms / bricks_count;
        if (*duration_ms < 100U)
            *duration_ms = 100U;
    }
    assert(longest_reach >= 0);
    printf("W10 diagnosis: placement=%u/%u samples, longest non-placement interval=%u ms; selected brick action=%u ms, frame=%u, squared reach=%d\n", active, count, longest_other * 50U,
           (unsigned)*duration_ms, selected, longest_reach);
    return selected;
}

static void placement_study_arm(building_clock_surface_t* renderer, int x, int y, int direction, int shoulder, int hand_x, int hand_y, building_clock_draw_color_t uniform,
                                building_clock_draw_color_t sleeve, building_clock_draw_color_t skin) {
    const int elbow_x = (x + direction * shoulder + hand_x) / 2 + (shoulder > 0 ? direction : -direction);
    const int elbow_y = (y - 9 + hand_y) / 2 + 2;
    draw_limb(renderer, x + direction * shoulder, y - 9, elbow_x, elbow_y, uniform);
    draw_limb(renderer, elbow_x, elbow_y, hand_x, hand_y, sleeve);
    fill_rect(renderer, hand_x, hand_y, 2, 2, skin);
}

static void draw_placement_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    building_clock_worker_t* worker = &scene->state.workers[0];
    const building_clock_job_t* job = worker->current_job_id < BUILDING_CLOCK_MAX_JOBS ? &scene->state.jobs[worker->current_job_id] : NULL;
    if (variant == 0U || worker->rope.phase != BUILDING_CLOCK_ROPE_WORK || job == NULL || job->kind != BUILDING_CLOCK_JOB_PLACE_SECTION) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    const uint8_t digit = job->subject.digit_id;
    assert(digit < BUILDING_CLOCK_DIGIT_COUNT && job->subject.section_id < scene->state.digits[digit].incoming.section_count);
    const building_clock_section_state_t* section = &scene->state.digits[digit].incoming.sections[job->subject.section_id];
    building_clock_rect_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
    const uint8_t count = building_clock_section_visible_bricks(scene->world->digit_work_areas[digit].envelope, scene->state.digits[digit].incoming.numeral, section->kind, bricks);
    assert(count > 0U && worker->rope.brick_index < count);
    uint32_t duration = job->action_duration_ms / count;
    if (duration < 100U)
        duration = 100U;
    unsigned progress = (unsigned)((uint64_t)worker->state_elapsed_ms * 1000U / duration);
    if (progress > 1000U)
        progress = 1000U;
    const int x = worker->position.x, y = worker->position.y;
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int body_x = x + (variant == 6U && progress >= 500U ? direction * 2 : 0);
    const int tx = worker->rope.work_position.x, ty = worker->rope.work_position.y - 8;
    const int start_x = x + direction * 6, start_y = y - 8;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    draw_rope_equipment(renderer, scene, 0U);
    const building_clock_rope_t rope = worker->rope;
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    worker_study_body(renderer, scene, design, body_x, y);
    worker->rope = rope;
    draw_limb(renderer, body_x - 1, y - 5, x - direction * 5, y - 4, uniform);
    draw_limb(renderer, x - direction * 5, y - 4, x - direction * 4, y - 1, uniform);
    fill_rect(renderer, x - direction * 4 - 1, y - 1, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, body_x + 1, y - 5, x + direction * 5, y - 3, uniform);
    draw_limb(renderer, x + direction * 5, y - 3, x + direction * 4, y, uniform);
    fill_rect(renderer, x + direction * 4 - 1, y, 4, 2, COLOR_BOOTS);
    unsigned reach = progress;
    if (variant == 4U)
        reach = progress < 300U ? 0U : (progress - 300U) * 1000U / 700U;
    else if (variant == 5U)
        reach = progress >= 750U ? 1000U : progress * 1000U / 750U;
    int bx = start_x + (tx - start_x) * (int)reach / 1000;
    int by = start_y + (ty - start_y) * (int)reach / 1000;
    if (variant == 2U)
        by -= (int)(progress < 500U ? progress * 4U / 500U : (1000U - progress) * 4U / 500U);
    else if (variant == 7U) {
        const int offset = progress < 750U ? 3 : (int)(1000U - progress) * 3 / 250;
        bx -= direction * offset;
    }
    int left_x = tx, left_y = ty + 3;
    int hand_x = bx, hand_y = by + 2;
    if (variant == 1U || variant == 3U) {
        left_x = bx - direction * 3;
        left_y = by + 2;
        hand_x = bx + direction * 3;
    } else if (variant == 5U && progress >= 750U) {
        left_x = tx - direction * 3;
        left_y = ty - 5 + (int)((progress - 750U) / 60U % 2U) * 3;
    } else if (variant == 6U) {
        left_x = tx + direction * 3;
        left_y = ty + 1;
    }
    if (variant == 4U) {
        fill_rect(renderer, tx - 4, ty + 3, 9, 1, COLOR_STEEL);
        if (progress < 300U) {
            left_x = tx - 4 + (int)progress * 8 / 300;
            left_y = ty + 2;
            draw_limb(renderer, left_x, left_y, left_x + direction * 3, left_y - 2, COLOR_BOOTS);
            fill_rect(renderer, left_x + direction * 2, left_y - 3, 4, 1, COLOR_STEEL);
        }
    }
    /* Match the accepted held-brick scale; installed masonry uses the same
     * shared section geometry as the reference. Hands stay in the foreground. */
    const bool turned = variant == 3U && progress < 450U;
    const uint16_t width = turned ? 4U : 6U, height = turned ? 6U : 4U;
    draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(bx - (int)width / 2), (int16_t)(by - (int)height / 2), width, height}, COLOR_MASONRY_LIGHT);
    placement_study_arm(renderer, body_x, y, direction, -2, left_x, left_y, uniform, sleeve, skin);
    placement_study_arm(renderer, body_x, y, direction, 2, hand_x, hand_y, uniform, sleeve, skin);
    if (variant == 6U)
        fill_rect(renderer, left_x, left_y - 1, 2, 4, skin);
    if (variant == 5U && progress >= 900U) {
        fill_rect(renderer, tx - 4, ty + 4, 1, 1, COLOR_MASONRY_DARK);
        fill_rect(renderer, tx + 3, ty + 5, 1, 1, COLOR_MASONRY_LIGHT);
    }
}

static void save_placement_studies(const char* directory) {
    static building_clock_world_t world;
    static building_clock_scene_snapshot_t frames[PLACEMENT_STUDY_FRAMES], scene;
    uint8_t actor = BUILDING_CLOCK_INVALID_ID;
    const unsigned count = record_placement_study(&world, frames, &actor);
    uint32_t duration_ms = 0U;
    const unsigned action = select_placement_action(frames, count, actor, &duration_ms);
    static const char* labels[8] = {"A CURRENT / REF", "B TWO-HAND CRADLE", "C HIGH LIFT", "D TURN BRICK", "E SPREAD MORTAR", "F PALM TAPS", "G BRACE WALL", "H BUTT + SLIDE"};
    static const char* headings[4] = {"HARD HAT", "HARD HAT MIRROR", "FLAT CAP", "FLAT CAP MIRROR"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1184, 1232, 16, SDL_PIXELFORMAT_RGB565);
    SDL_Surface* stage = SDL_CreateRGBSurfaceWithFormat(0, 480, 480, 16, SDL_PIXELFORMAT_RGB565);
    SDL_Surface* tile = SDL_CreateRGBSurfaceWithFormat(0, 38, 33, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL && stage != NULL && tile != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    building_clock_surface_t* actor_renderer = building_clock_sdl_surface_create(stage);
    assert(renderer != NULL && actor_renderer != NULL);
    /* Sample the entire renderer action, including phases shorter than a
     * simulation quantum. Expand only this contact sheet, not the game. */
    const unsigned action_frames = 33U;
    for (unsigned frame = 0U; frame < action_frames + 3U; frame++) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W10 / ONE BRICK ACTION / ISOLATED WORKER + TARGET OUTLINE / NO TRAVEL OR WAITING");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "ACTION EXPANDED TO 1.3 SECONDS FOR POSE REVIEW ONLY / NATIVE + EXACT 4X / GAMEPLAY TIMING UNCHANGED");
        for (unsigned group = 0U; group < 4U; group++)
            draw_text(renderer, 150 + (int)group * 240, 46, 1, COLOR_WORKER, headings[group]);
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 80 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, labels[variant]);
            if (frame >= action_frames)
                continue;
            for (unsigned group = 0U; group < 4U; group++) {
                scene = frames[action];
                scene.state.workers[0] = scene.state.workers[actor];
                scene.state.workers[0].state_elapsed_ms = duration_ms * frame / (action_frames - 1U);
                scene.worker_presentation_positions[0] = scene.worker_presentation_positions[actor];
                scene.state.worker_count = 1U;
                set_color(actor_renderer, COLOR_BACKGROUND);
                (void)building_clock_draw_clear(actor_renderer);
                /* The terracotta wall obscured both the held brick and the
                 * hands in the previous sheet. Keep only the real target's
                 * outline behind the unchanged worker/material artwork. */
                const building_clock_worker_t* worker = &scene.state.workers[0];
                const building_clock_job_t* job = &scene.state.jobs[worker->current_job_id];
                const uint8_t digit = job->subject.digit_id;
                const building_clock_digit_structure_t* structure = &scene.state.digits[digit].incoming;
                building_clock_rect_t target_bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                const uint8_t target_count =
                    building_clock_section_visible_bricks(world.digit_work_areas[digit].envelope, structure->numeral, structure->sections[job->subject.section_id].kind, target_bricks);
                assert(worker->rope.brick_index < target_count);
                outline_rect(actor_renderer, target_bricks[worker->rope.brick_index], COLOR_STEEL_DARK);
                const building_clock_scene_snapshot_t before = scene;
                draw_placement_study(actor_renderer, &scene, variant, group < 2U ? 0U : 3U);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                const int sx = scene.worker_presentation_positions[0].x - 18, sy = scene.worker_presentation_positions[0].y - 27;
                assert(sx >= 0 && sx + tile->w <= stage->w && sy >= 0 && sy + tile->h <= stage->h);
                for (int iy = 0; iy < tile->h; iy++) {
                    const uint16_t* source = (const uint16_t*)((const uint8_t*)stage->pixels + (sy + iy) * stage->pitch);
                    uint16_t* target = (uint16_t*)((uint8_t*)tile->pixels + iy * tile->pitch);
                    for (int ix = 0; ix < tile->w; ix++)
                        target[ix] = source[sx + (group % 2U == 0U ? ix : tile->w - 1 - ix)];
                }
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    SDL_Rect target = {154 + (int)group * 240 + (size == 0U ? 0 : 44), top + 120 - 33 * scale, 38 * scale, 33 * scale};
                    assert(SDL_BlitScaled(tile, NULL, canvas, &target) == 0);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/placement_action_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(actor_renderer);
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(tile);
    SDL_FreeSurface(stage);
    SDL_FreeSurface(canvas);
    puts("Placement studies: one real brick action, densely sampled at 33 phases; review playback 40 ms/frame, no gameplay changes");
}
