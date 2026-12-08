/* Host-only proposals for presenting one carried masonry kit. The reference
 * uses the real load/worker draw order. No transport or inventory is changed. */
static void carry_study_body(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned design, int x, int y) {
    building_clock_worker_t* worker = &scene->state.workers[0];
    const uint8_t load = worker->carried_load_id;
    const building_clock_draw_rect_t original_clip = renderer->clip;
    worker->carried_load_id = BUILDING_CLOCK_INVALID_ID;
    worker_study_body(renderer, scene, design, x, y);
    const int scale = (int)renderer->scale;
    renderer->clip = (building_clock_draw_rect_t){(x - 8) * scale, (y - 3) * scale, 17 * scale, 6 * scale};
    draw_worker_design(renderer, scene, 0U, false, design);
    renderer->clip = original_clip;
    worker->carried_load_id = load;
}

static void carry_study_arm(building_clock_surface_t* renderer, int x, int y, int direction, int shoulder, int elbow_x, int elbow_y, int hand_x, int hand_y, building_clock_draw_color_t uniform,
                            building_clock_draw_color_t sleeve, building_clock_draw_color_t skin) {
    draw_limb(renderer, x + direction * shoulder, y - 9, x + direction * elbow_x, y + elbow_y, uniform);
    draw_limb(renderer, x + direction * elbow_x, y + elbow_y, x + direction * hand_x, y + hand_y, sleeve);
    fill_rect(renderer, x + direction * hand_x, y + hand_y, 2, 2, skin);
}

static void carry_study_basket(building_clock_surface_t* renderer, int x, int y, int width, int height) {
    fill_rect(renderer, x - width / 2, y - height, width, height, COLOR_BOOTS);
    fill_rect(renderer, x - width / 2, y - height, width, 1, COLOR_ROPE);
    fill_rect(renderer, x - width / 2, y - 1, width, 1, COLOR_ROPE);
    for (int rib = -width / 2 + 2; rib < width / 2; rib += 3)
        fill_rect(renderer, x + rib, y - height + 1, 1, height - 2, COLOR_ROPE);
    draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x - 4), (int16_t)(y - height - 2), 5U, 3U}, COLOR_MASONRY_LIGHT);
    draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x + 1), (int16_t)(y - height - 2), 5U, 3U}, COLOR_MASONRY_LIGHT);
}

static void draw_carry_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    if (variant == 0U) {
        draw_loads(renderer, scene);
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    if (variant == 1U) {
        draw_loads(renderer, scene);
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    const building_clock_worker_t* worker = &scene->state.workers[0];
    const unsigned frame = worker_frame(scene, worker, 0U);
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    const int bob = frame % 4U == 1U ? -1 : 0;
    int front_x = 8, front_y = -7, elbow_x = 5, elbow_y = -7;
    int back_x = 4, back_y = -7, back_elbow_x = 0, back_elbow_y = -6;
    if (variant == 5U) {
        /* A back-mounted hod: show straps behind the shared torso. */
        carry_study_basket(renderer, x - direction * 5, y - 7, 9, 10);
        draw_limb(renderer, x - direction * 7, y - 15, x + direction, y - 10, COLOR_ROPE);
    }
    carry_study_body(renderer, scene, design, x, y);
    if (variant == 2U) {
        /* Three visible bricks, split between the two hands. */
        front_x = 6;
        front_y = -4;
        elbow_y = -6;
        back_x = -6;
        back_y = -4;
        back_elbow_x = -5;
        back_elbow_y = -6;
        draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x + direction * 6 - 3), (int16_t)(y - 6 + bob), 6U, 3U}, COLOR_MASONRY_LIGHT);
        draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x + direction * 6 - 3), (int16_t)(y - 9 + bob), 6U, 3U}, COLOR_MASONRY);
        draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x - direction * 6 - 3), (int16_t)(y - 6 + bob), 6U, 3U}, COLOR_MASONRY_LIGHT);
    } else if (variant == 3U) {
        /* Shoulder stack, with the supporting hand beneath real bricks. */
        front_x = 8;
        front_y = -11;
        elbow_x = 5;
        elbow_y = -8;
        back_x = -5 + (int)(frame % 3U);
        back_y = -6;
        back_elbow_x = -4;
        for (int brick = 0; brick < 3; brick++)
            draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(x + direction * 9 - 3), (int16_t)(y - 13 - brick * 3), 6U, 3U}, COLOR_MASONRY_LIGHT);
    } else if (variant == 4U) {
        /* Lower one-handed basket; free arm can counterbalance the load. */
        front_x = 8;
        front_y = -4;
        elbow_y = -5;
        back_x = -5 + (int)(frame % 3U);
        back_y = -6;
        back_elbow_x = -4;
        carry_study_basket(renderer, x + direction * 8, y - 1, 10, 6);
        draw_limb(renderer, x + direction * 4, y - 7, x + direction * 8, y - 10, COLOR_ROPE);
        draw_limb(renderer, x + direction * 8, y - 10, x + direction * 12, y - 7, COLOR_ROPE);
    } else if (variant == 5U) {
        front_x = 5 - (int)(frame % 3U);
        front_y = -6;
        back_x = -5 + (int)(frame % 3U);
        back_y = -6;
        back_elbow_x = -4;
        draw_limb(renderer, x - direction * 2, y - 10, x + direction * 2, y - 5, COLOR_ROPE);
    } else if (variant == 6U) {
        /* Small wooden tray: the hands visibly support the base. */
        front_x = 10;
        front_y = -5;
        back_x = 3;
        back_y = -5;
        const int center = x + direction * 6;
        fill_rect(renderer, center - 7, y - 4, 15, 2, COLOR_ROPE);
        for (int brick = 0; brick < 3; brick++)
            draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(center - 6 + brick * 4), (int16_t)(y - 7), 4U, 3U}, COLOR_MASONRY_LIGHT);
    } else {
        /* Bricks hugged against the chest, without a basket obscuring them. */
        front_x = 9;
        front_y = -6;
        back_x = 4;
        back_y = -5;
        const int center = x + direction * 6;
        for (int brick = 0; brick < 3; brick++)
            draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(center - 3 + brick % 2), (int16_t)(y - 5 - brick * 3), 7U, 3U}, COLOR_MASONRY_LIGHT);
    }
    carry_study_arm(renderer, x, y, direction, -2, back_elbow_x, back_elbow_y, back_x, back_y, uniform, sleeve, skin);
    carry_study_arm(renderer, x, y, direction, 2, elbow_x, elbow_y, front_x, front_y, uniform, sleeve, skin);
}

static void save_carry_studies(const char* directory) {
    static const char* labels[8] = {"A CURRENT / REF", "B TWO HANDS", "C SPLIT LOAD", "D SHOULDER", "E LOW BASKET", "F BACK HOD", "G WOODEN TRAY", "H HUGGED STACK"};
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
    worker->carried_load_id = 0U;
    scene.state.loads[0] = (building_clock_load_t){.status = BUILDING_CLOCK_LOAD_CARRIED, .material_kind = BUILDING_CLOCK_MATERIAL_LOOSE_MASONRY, .quantity = 3U, .carrier_worker_id = 0U};
    for (unsigned frame = 0U; frame < 96U; frame++) {
        const uint32_t ms = frame * 30U;
        const int distance = (int)(ms / BUILDING_CLOCK_WALK_MS_PER_UNIT);
        scene.state.elapsed_ms = ms;
        worker->position = (building_clock_point_t){(int16_t)distance, 0};
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W3 / CARRYING MASONRY / A ACTUAL REFERENCE + SEVEN HOST-ONLY STUDIES");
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
                    draw_carry_study(renderer, &scene, variant, group < 2U ? 0U : 3U);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/carry_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Carry studies: eight rows, both designs/directions at 1x/4x, 96 frames at 30 ms; scene read-only, gameplay unchanged");
}

static void test_selected_carry(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    world.navigation.edge_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->carried_load_id = 0U;
    worker->reserved_edge_id = 0U;
    building_clock_load_t* load = &scene.state.loads[0];
    *load = (building_clock_load_t){.status = BUILDING_CLOCK_LOAD_CARRIED, .quantity = 3U, .carrier_worker_id = 0U};
    assert(two_handed_carry(&scene, 0U));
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
    load->quantity = 0U;
    const uint32_t empty = draw_and_hash(renderer, canvas, &scene);
    load->quantity = 1U;
    const uint32_t one = draw_and_hash(renderer, canvas, &scene);
    load->quantity = 3U;
    const uint32_t full = draw_and_hash(renderer, canvas, &scene);
    assert(empty != one && one != full && empty != full);
    load->placement_progress_per_mille = 1000U;
    assert(empty == draw_and_hash(renderer, canvas, &scene));
    load->placement_progress_per_mille = 0U;
    for (unsigned excluded = 0U; excluded < 5U; excluded++) {
        static const building_clock_worker_state_kind_t states[] = {BUILDING_CLOCK_WORKER_CLIMB, BUILDING_CLOCK_WORKER_HAMMER, BUILDING_CLOCK_WORKER_OPERATE_MACHINERY, BUILDING_CLOCK_WORKER_DRINK,
                                                                    BUILDING_CLOCK_WORKER_FINISH_JOB};
        worker->state = states[excluded];
        assert(!two_handed_carry(&scene, 0U));
    }
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    worker->rope.phase = BUILDING_CLOCK_ROPE_DESCEND;
    assert(!two_handed_carry(&scene, 0U));
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    worker->balance.duration_ms = 2500U;
    assert(!two_handed_carry(&scene, 0U));
    worker->balance.duration_ms = 0U;
    load->carrier_worker_id = BUILDING_CLOCK_INVALID_ID;
    assert(!two_handed_carry(&scene, 0U));
    load->carrier_worker_id = 0U;
    load->status = BUILDING_CLOCK_LOAD_STAGED;
    assert(!two_handed_carry(&scene, 0U));
    puts("Carry B: real load ownership/quantity, both hats/facings, read-only replay; ladder/rope/action poses preserved");
}
