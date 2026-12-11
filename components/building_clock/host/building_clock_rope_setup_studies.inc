/* Host-only W8 poses over recorded ALIGN and SHIFT excursions. The shared
 * simulation supplies every worker/anchor position; no movement is invented. */
enum { ROPE_SETUP_FRAMES = 40 };
typedef struct {
    building_clock_scene_snapshot_t scene;
    building_clock_worker_t workers[ROPE_SETUP_FRAMES];
    uint64_t times[ROPE_SETUP_FRAMES];
    unsigned count;
    uint8_t actor;
} rope_setup_clip_t;

static void record_rope_clips(building_clock_world_t* world, rope_setup_clip_t clips[2], bool vertical) {
    static building_clock_simulation_t simulation;
    static rope_setup_clip_t runs[2];
    static building_clock_scene_snapshot_t scene;
    memset(clips, 0, 2U * sizeof(*clips));
    memset(runs, 0, sizeof(runs));
    const building_clock_world_selection_result_t selection = building_clock_select_world(world, DEFAULT_SEED, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(selection.status <= BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK);
    for (unsigned step = 0U; step < 1800U; step++) {
        assert(building_clock_simulation_step(&simulation, world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(building_clock_scene_capture(world, &simulation, &scene) == BUILDING_CLOCK_SCENE_OK);
        for (unsigned kind = 0U; kind < 2U; kind++) {
            const building_clock_rope_phase_t phase =
                vertical ? (kind == 0U ? BUILDING_CLOCK_ROPE_DESCEND : BUILDING_CLOCK_ROPE_ASCEND) : (kind == 0U ? BUILDING_CLOCK_ROPE_ALIGN : BUILDING_CLOCK_ROPE_SHIFT);
            const building_clock_worker_state_kind_t motion = vertical ? BUILDING_CLOCK_WORKER_CLIMB : BUILDING_CLOCK_WORKER_WALK;
            rope_setup_clip_t* run = &runs[kind];
            if (run->count != 0U && (scene.state.workers[run->actor].rope.phase != phase || scene.state.workers[run->actor].state != motion))
                run->count = 0U;
            if (run->count == 0U) {
                uint8_t actor = BUILDING_CLOCK_INVALID_ID;
                for (uint8_t id = 0U; id < scene.state.worker_count; id++) {
                    if (scene.state.workers[id].rope.phase == phase && scene.state.workers[id].state == motion) {
                        actor = id;
                        break;
                    }
                }
                if (actor == BUILDING_CLOCK_INVALID_ID)
                    continue;
                run->actor = actor;
                run->scene = scene;
            }
            if (run->count < ROPE_SETUP_FRAMES) {
                run->workers[run->count] = scene.state.workers[run->actor];
                run->times[run->count] = scene.state.elapsed_ms;
                run->count++;
                if (run->count > clips[kind].count)
                    clips[kind] = *run;
            }
        }
    }
    for (unsigned kind = 0U; kind < 2U; kind++) {
        assert(clips[kind].count >= 4U);
        const char* action = vertical ? (kind == 0U ? "descent" : "ascent") : (kind == 0U ? "roof alignment" : "suspended shift");
        printf("W%u %s: real worker %u, start=%" PRIu64 " ms, %u samples at 50 ms\n", vertical ? 9U : 8U, action, clips[kind].actor, clips[kind].times[0], clips[kind].count);
    }
}

static void draw_rope_setup_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    if (variant == 0U || variant == 4U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    building_clock_worker_t* worker = &scene->state.workers[0];
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const bool suspended = worker->position.y > worker->rope.anchor.y;
    const unsigned beat = worker_frame(scene, worker, 0U) % 4U;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    draw_rope_equipment(renderer, scene, 0U);
    /* Draw the accepted head/torso without drawing the rope twice through its
     * foreground details. This changes only the host's copied view. */
    const building_clock_rope_t rope = worker->rope;
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    worker_study_body(renderer, scene, design, x, y);
    worker->rope = rope;
    if (suspended) {
        draw_limb(renderer, x - 1, y - 5, x - direction * 5, y - 4, uniform);
        draw_limb(renderer, x - direction * 5, y - 4, x - direction * 4, y - 1, uniform);
        fill_rect(renderer, x - direction * 4 - 1, y - 1, 4, 2, COLOR_BOOTS);
        draw_limb(renderer, x + 1, y - 5, x + direction * 5, y - 3, uniform);
        draw_limb(renderer, x + direction * 5, y - 3, x + direction * 4, y, uniform);
        fill_rect(renderer, x + direction * 4 - 1, y, 4, 2, COLOR_BOOTS);
    } else {
        const building_clock_draw_rect_t clip = renderer->clip;
        renderer->clip = (building_clock_draw_rect_t){x - 8, y - 3, 17, 6};
        draw_worker_design(renderer, scene, 0U, false, design);
        renderer->clip = clip;
    }
    int front_x = 3, front_y = -7, elbow_x = 5, elbow_y = -8;
    int back_x = -2, back_y = -7, back_elbow_x = -4, back_elbow_y = -8;
    if (variant == 2U) {
        front_x = 3;
        front_y = -14 + (int)beat * 2;
        elbow_y = -10;
        back_x = -1;
        back_y = -10;
    } else if (variant == 3U) {
        front_x = 0;
        front_y = -17;
        elbow_x = 5;
        elbow_y = -13;
        back_x = -1;
        back_y = -6;
    } else if (variant == 5U) {
        front_x = 6;
        front_y = -8;
        elbow_x = 3;
        elbow_y = -6;
        back_x = -1;
        back_y = -12;
        back_elbow_x = -5;
        back_elbow_y = -10;
    } else if (variant == 6U) {
        front_x = 1;
        front_y = beat < 2U ? -17 : -12;
        elbow_x = 5;
        elbow_y = -11;
        back_x = -1;
        back_y = beat < 2U ? -12 : -17;
        back_elbow_y = -11;
    } else if (variant == 7U) {
        front_x = 2;
        front_y = -9 + (int)(beat % 2U);
        elbow_x = 3;
        elbow_y = -7;
        back_x = -2;
        back_y = -9;
        back_elbow_x = -3;
        back_elbow_y = -7;
    }
    /* A short operating cord leads back to the real harness/descender. */
    draw_limb(renderer, x, y - 5, x + direction * front_x, y + front_y, COLOR_ROPE);
    fill_rect(renderer, x - 1, y - 8, 3, 5, COLOR_STEEL);
    carry_study_arm(renderer, x, y, direction, -2, back_elbow_x, back_elbow_y, back_x, back_y, uniform, sleeve, skin);
    carry_study_arm(renderer, x, y, direction, 2, elbow_x, elbow_y, front_x, front_y, uniform, sleeve, skin);
}

static void test_selected_rope_setup(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    static const int8_t reel_x[4] = {5, 6, 5, 4};
    static const int8_t reel_y[4] = {-10, -9, -8, -9};
    for (unsigned kind = 0U; kind < 2U; kind++) {
        worker->rope.phase = kind == 0U ? BUILDING_CLOCK_ROPE_ALIGN : BUILDING_CLOCK_ROPE_SHIFT;
        worker->rope.anchor = (building_clock_point_t){65, 150};
        assert(rope_reel_pose(worker));
        for (unsigned cap = 0U; cap < 2U; cap++) {
            worker->incarnation = (uint8_t)cap;
            for (unsigned facing = 0U; facing < 2U; facing++) {
                worker->facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                for (int distance = 0; distance < 24; distance++) {
                    worker->position = (building_clock_point_t){(int16_t)(65 + distance), (int16_t)(kind == 0U ? 150 : 190)};
                    scene.worker_presentation_positions[0] = worker->position;
                    const building_clock_scene_snapshot_t before = scene;
                    const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    assert(hash == draw_and_hash(renderer, canvas, &scene));
                    /* Extra elapsed time alone cannot spin a stationary reel.
                     * Roof walking still has its existing leg cadence. */
                    scene.state.elapsed_ms += 50U;
                    const uint32_t later = draw_and_hash(renderer, canvas, &scene);
                    if (kind == 1U)
                        assert(hash == later);
                    const unsigned beat = (unsigned)((abs(worker->position.x) + abs(worker->position.y)) / 3) % 4U;
                    const int direction = facing == 0U ? 1 : -1;
                    const int x = worker->position.x + direction * reel_x[beat], y = worker->position.y + reel_y[beat];
                    const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
                    const building_clock_draw_color_t skin = cap == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
                    assert(row[x] == SDL_MapRGBA(canvas->format, skin.r, skin.g, skin.b, skin.a));
                }
            }
        }
    }
    worker->state = BUILDING_CLOCK_WORKER_WAIT;
    assert(!rope_reel_pose(worker));
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->balance.duration_ms = 2500U;
    assert(!rope_reel_pose(worker));
    worker->balance.duration_ms = 0U;
    static const building_clock_rope_phase_t other_phases[] = {BUILDING_CLOCK_ROPE_NONE, BUILDING_CLOCK_ROPE_DESCEND, BUILDING_CLOCK_ROPE_ASCEND, BUILDING_CLOCK_ROPE_WORK, BUILDING_CLOCK_ROPE_RETURN};
    for (unsigned phase = 0U; phase < sizeof(other_phases) / sizeof(other_phases[0]); phase++) {
        worker->rope.phase = other_phases[phase];
        assert(!rope_reel_pose(worker));
    }
    puts("Rope E: both hats/facings, roof/suspended motion, position-driven reel, read-only replay; waits/vertical travel/placement preserved");
}

static void draw_rope_travel_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design);

static void save_rope_studies(const char* directory, bool vertical) {
    static building_clock_world_t world;
    static rope_setup_clip_t clips[2];
    static building_clock_scene_snapshot_t scene;
    record_rope_clips(&world, clips, vertical);
    static const char* setup_labels[8] = {"A CURRENT / REF", "B CLIP CHECK", "C PULL CORD", "D HIGH GRIP", "E HAND REEL", "F GUIDE + BRAKE", "G OVERHAND PULL", "H COMPACT RIG"};
    static const char* travel_labels[8] = {"A CURRENT / REF", "B BELAY GRIP", "C HAND OVER HAND", "D SIT + BRAKE", "E BOOT ASCENDER", "F COMPACT CLIMB", "G LONG PULL", "H REEL ASSIST"};
    static const char* setup_headings[4] = {"HARD HAT ALIGN", "HARD HAT SHIFT", "FLAT CAP ALIGN", "FLAT CAP SHIFT"};
    static const char* travel_headings[4] = {"HARD HAT DOWN", "HARD HAT UP", "FLAT CAP DOWN", "FLAT CAP UP"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1184, 1232, 16, SDL_PIXELFORMAT_RGB565);
    SDL_Surface* stage = SDL_CreateRGBSurfaceWithFormat(0, 480, 480, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL && stage != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    building_clock_surface_t* actor_renderer = building_clock_sdl_surface_create(stage);
    assert(renderer != NULL && actor_renderer != NULL);
    const unsigned length = clips[0].count > clips[1].count ? clips[0].count : clips[1].count;
    for (unsigned frame = 0U; frame < length + 6U; frame++) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER,
                  vertical ? "W9 / ROPE DESCENT + ASCENT / A ACTUAL ART + SEVEN HOST-ONLY HANDLING STUDIES" : "W8 / ROPE ALIGNMENT + REPOSITIONING / A ACTUAL ART + SEVEN HOST-ONLY HANDLING STUDIES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "REAL RECORDED MOTION / CAMERA TRACKS WORKER / NATIVE + EXACT 4X / SUSPENDED ROPE CONTINUES ABOVE CROP");
        for (unsigned group = 0U; group < 4U; group++)
            draw_text(renderer, 150 + (int)group * 240, 46, 1, COLOR_WORKER, vertical ? travel_headings[group] : setup_headings[group]);
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 80 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, vertical ? travel_labels[variant] : setup_labels[variant]);
            for (unsigned group = 0U; group < 4U; group++) {
                const rope_setup_clip_t* clip = &clips[group % 2U];
                if (frame >= clip->count)
                    continue;
                scene = clip->scene;
                scene.state.elapsed_ms = clip->times[frame];
                scene.state.worker_count = 1U;
                scene.state.workers[0] = clip->workers[frame];
                building_clock_worker_t* worker = &scene.state.workers[0];
                scene.worker_presentation_positions[0] = worker->position;
                worker->tended_builder_id = BUILDING_CLOCK_INVALID_ID;
                set_color(actor_renderer, COLOR_BACKGROUND);
                (void)building_clock_draw_clear(actor_renderer);
                draw_platforms(actor_renderer, &world);
                const building_clock_scene_snapshot_t before = scene;
                if (vertical)
                    draw_rope_travel_study(actor_renderer, &scene, variant, group < 2U ? 0U : 3U);
                else
                    draw_rope_setup_study(actor_renderer, &scene, variant, group < 2U ? 0U : 3U);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                SDL_Rect source = {worker->position.x - 18, worker->position.y - 27, 38, 33};
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    SDL_Rect target = {154 + (int)group * 240 + (size == 0U ? 0 : 44), top + 120 - 33 * scale, 38 * scale, 33 * scale};
                    assert(SDL_BlitScaled(stage, &source, canvas, &target) == 0);
                }
            }
        }
        char path[512];
        const int count = snprintf(path, sizeof(path), "%s/%s_%03u.png", directory, vertical ? "rope_travel" : "rope_setup", frame);
        assert(count > 0 && (size_t)count < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(actor_renderer);
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(stage);
    SDL_FreeSurface(canvas);
    puts("Rope studies: eight rows over real motion recordings at 50 ms; presentation-only proposals, no simulation changes");
}
