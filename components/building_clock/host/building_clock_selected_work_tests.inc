/* Focused checks for the batch selections. No simulation stepping or private
 * renderer state is needed: all poses are pure samples of semantic input. */
static uint32_t selected_crane_hash(building_clock_surface_t* renderer, SDL_Surface* canvas, const building_clock_scene_snapshot_t* scene) {
    set_color(renderer, COLOR_BACKGROUND);
    (void)building_clock_draw_clear(renderer);
    draw_machinery(renderer, scene);
    draw_loads(renderer, scene);
    uint32_t hash = UINT32_C(2166136261);
    for (int y = 0; y < canvas->h; y++) {
        const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
        for (int x = 0; x < canvas->w; x++)
            hash = (hash ^ row[x]) * UINT32_C(16777619);
    }
    return hash;
}

static void test_selected_mouse_and_sling(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    const uint16_t pink = (uint16_t)SDL_MapRGB(canvas->format, COLOR_MOUSE_PAWS.r, COLOR_MOUSE_PAWS.g, COLOR_MOUSE_PAWS.b);
    for (int facing = -1; facing <= 1; facing += 2) {
        building_clock_animal_story_t story = {.phase = BUILDING_CLOCK_ANIMALS_CHASE_MOUSE};
        story.mouse = (building_clock_animal_t){.visible = true, .position = {112, 150}, .facing = (int8_t)facing, .pose = BUILDING_CLOCK_ANIMAL_SKID};
        for (unsigned ms = 0U; ms <= 150U; ms += 75U) {
            story.mouse.pose_elapsed_ms = (uint16_t)ms;
            const building_clock_animal_story_t before = story;
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_mouse(renderer, &story);
            const int tail_x = 112 - facing * 11, tail_y = ms == 75U ? 141 : 149;
            assert(renderer->pixels[(size_t)tail_y * renderer->stride + (size_t)tail_x] == pink);
            assert(memcmp(&before, &story, sizeof(story)) == 0);
        }
    }
    const building_clock_point_t top = {100, 100}, bottom = {80, 125};
    const uint16_t rope = (uint16_t)SDL_MapRGB(canvas->format, COLOR_ROPE.r, COLOR_ROPE.g, COLOR_ROPE.b);
    uint16_t reference[26][21];
    for (unsigned pass = 0U; pass < 4U; pass++) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        if (pass == 0U) {
            review_line(renderer, top.x, top.y, bottom.x, bottom.y, COLOR_ROPE);
            for (int y = 100; y <= 125; y++)
                memcpy(reference[y - 100], &renderer->pixels[(size_t)y * renderer->stride + 80U], sizeof(reference[0]));
        } else {
            draw_crane_sling_strand(renderer, top, bottom, pass == 1U ? 1000U : 250U, pass != 2U);
            if (pass == 1U) {
                for (int y = 100; y <= 125; y++)
                    assert(memcmp(reference[y - 100], &renderer->pixels[(size_t)y * renderer->stride + 80U], sizeof(reference[0])) == 0);
            } else {
                const building_clock_point_t anchored = pass == 2U ? top : bottom;
                const building_clock_point_t absent = pass == 2U ? bottom : top;
                assert(renderer->pixels[(size_t)anchored.y * renderer->stride + (size_t)anchored.x] == rope);
                assert(renderer->pixels[(size_t)absent.y * renderer->stride + (size_t)absent.x] != rope);
            }
        }
    }
    puts("Mouse M6 F: mirrored 150 ms tail counterbalance; sling review: anchored growth from either end and unchanged complete strand");
}

static void test_selected_crane_sway(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.crane_count = world.crane_count = 1U;
    world.cranes[0] = (building_clock_crane_layout_t){.base_position = {70, 200}, .home_hook_position = {160, 80}, .working_area = {70, 80, 180, 120}};
    building_clock_crane_t* crane = &scene.state.cranes[0];
    scene.state.loads[0] = (building_clock_load_t){.status = BUILDING_CLOCK_LOAD_SUSPENDED, .machinery_id = 0U, .quantity = 3U, .companion_load_id = BUILDING_CLOCK_INVALID_ID};
    crane->suspended_load_id = 0U;
    crane->load_attached_ms = 1000U;
    assert(crane_sling_progress(crane, 999U) == 0U);
    assert(crane_sling_progress(crane, 1000U) == 0U);
    assert(crane_sling_progress(crane, 1150U) == 500U);
    assert(crane_sling_progress(crane, 1300U) == 1000U);
    assert(crane_sling_progress(crane, UINT64_C(0x100000000)) == 1000U);
    scene.state.elapsed_ms = 2000U;
    for (int direction = -1; direction <= 1; direction += 2) {
        crane->pickup_position = (building_clock_point_t){160, 200};
        crane->delivery_position = (building_clock_point_t){(int16_t)(160 + direction * 72), 200};
        crane->travel_y = 80;
        crane->status = BUILDING_CLOCK_CRANE_LIFTING;
        for (int y = 200; y >= 80; y--) {
            crane->hook_position = (building_clock_point_t){160, (int16_t)y};
            assert(crane_cargo_sway(crane) == 0);
        }
        crane->status = BUILDING_CLOCK_CRANE_CARRYING;
        int previous = 0;
        for (int x = 0; x <= 72; x++) {
            crane->hook_position.x = (int16_t)(160 + direction * x);
            const int lag = direction * crane_cargo_sway(crane);
            assert(lag <= 0 && lag >= -6);
            assert(x + lag >= previous && x + lag <= previous + 2);
            if (x == 1)
                assert(lag == -1); /* Trolley moves; pallet initially stays put. */
            previous = x + lag;
        }
        assert(previous == 72 && crane_cargo_sway(crane) == 0);
        crane->status = BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION;
        unsigned excursions = 0U;
        int last_sign = 0, maximum[3] = {0, 0, 0};
        for (int y = 80; y <= 200; y++) {
            crane->hook_position.y = (int16_t)y;
            const int offset = direction * crane_cargo_sway(crane);
            const int sign = offset == 0 ? 0 : offset > 0 ? 1 : -1;
            if (sign != 0 && sign != last_sign) {
                assert(excursions < 3U);
                assert(sign == (excursions == 1U ? -1 : 1));
                excursions++;
                last_sign = sign;
            }
            if (sign != 0 && abs(offset) > maximum[excursions - 1U])
                maximum[excursions - 1U] = abs(offset);
            scene.state.loads[0].position = (building_clock_point_t){crane->hook_position.x, (int16_t)(y + 9)};
            const building_clock_scene_snapshot_t before = scene;
            const uint32_t first = selected_crane_hash(renderer, canvas, &scene);
            assert(selected_crane_hash(renderer, canvas, &scene) == first);
            assert(memcmp(&before, &scene, sizeof(scene)) == 0);
        }
        assert(excursions == 3U && maximum[0] == 6 && maximum[1] == 4 && maximum[2] == 2);
        assert(crane_cargo_sway(crane) == 0);
        crane->hook_position.y = 100;
        crane->abort_requested = true;
        assert(crane_cargo_sway(crane) == 0);
        crane->abort_requested = false;
        crane->returning_cargo = true;
        assert(crane_cargo_sway(crane) == 0);
        crane->returning_cargo = false;
        crane->delivery_position.x = crane->pickup_position.x;
        assert(crane_cargo_sway(crane) == 0);
    }
    puts("Crane sway: no vertical-lift motion, initial lag, three mirrored 6/4/2 pixel excursions, exact settlement; deterministic read-only drawing");
}

static void test_selected_crane_release(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    const building_clock_point_t position = {112, 139};
    uint16_t reference[32][48];
    for (unsigned age = 0U; age <= 600U; age += 20U) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        review_released_sling(renderer, -1, 11U, age); /* Narrower E2 D. */
        review_released_sling(renderer, 1, 11U, age);
        for (size_t y = 0U; y < 32U; y++)
            memcpy(reference[y], &renderer->pixels[(120U + y) * renderer->stride + 88U], sizeof(reference[y]));
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_released_crane_slings(renderer, position, false, age);
        for (size_t y = 0U; y < 32U; y++)
            assert(memcmp(reference[y], &renderer->pixels[(120U + y) * renderer->stride + 88U], sizeof(reference[y])) == 0);
    }
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.crane_count = world.crane_count = 1U;
    building_clock_crane_t* crane = &scene.state.cranes[0];
    *crane = (building_clock_crane_t){.status = BUILDING_CLOCK_CRANE_RETURNING, .hook_position = {200, 80}, .travel_y = 80, .load_released_ms = 1000U, .released_load_position = position};
    memset(scene.state.loads, 0, sizeof(scene.state.loads)); /* Recycled cargo slots. */
    const uint16_t rope = (uint16_t)SDL_MapRGB(canvas->format, COLOR_ROPE.r, COLOR_ROPE.g, COLOR_ROPE.b);
    const uint16_t background = (uint16_t)SDL_MapRGB(canvas->format, COLOR_BACKGROUND.r, COLOR_BACKGROUND.g, COLOR_BACKGROUND.b);
    for (unsigned paired = 0U; paired < 2U; paired++) {
        crane->released_load_paired = paired != 0U;
        for (unsigned age = 0U; age <= 600U; age += 20U) {
            scene.state.elapsed_ms = 1000U + age;
            const building_clock_scene_snapshot_t before = scene;
            const uint32_t first = selected_crane_hash(renderer, canvas, &scene);
            assert(selected_crane_hash(renderer, canvas, &scene) == first);
            assert(memcmp(&before, &scene, sizeof(scene)) == 0);
            unsigned pixels = 0U;
            for (size_t y = 125U; y < 150U; y++) {
                for (size_t x = 95U; x < 132U; x++)
                    pixels += renderer->pixels[y * renderer->stride + x] == rope ? 1U : 0U;
            }
            if (age < 400U)
                assert(pixels > 0U);
            if (age >= 520U)
                assert(pixels == 0U);
        }
    }
    set_color(renderer, COLOR_BACKGROUND);
    (void)building_clock_draw_clear(renderer);
    *crane = (building_clock_crane_t){.status = BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION, .hook_position = {112, 130}, .travel_y = 93};
    const building_clock_load_t load = {.position = position, .companion_load_id = BUILDING_CLOCK_INVALID_ID};
    draw_suspended_crane_load(renderer, crane, &load, 1000U, false);
    for (size_t y = 147U; y < 155U; y++)
        assert(renderer->pixels[y * renderer->stride + 119U] == background);
    puts("Crane release: pixel-exact E2 D, paired/single loads, slot reuse, bounded expiry and no dangling tag rope");
}

static void test_selected_binoculars(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    uint16_t reference[40][64];
    for (int d = -1; d <= 1; d += 2) {
        const building_clock_point_t focus = {(int16_t)(d > 0 ? 147 : 77), 118};
        int lowest = INT_MAX, highest = INT_MIN;
        for (unsigned ms = 0U; ms < 5600U; ms += 40U) {
            const binocular_gesture_t pose = binocular_gesture(112, 150, d, focus, ms);
            if (ms >= 600U && ms <= 4100U) {
                assert(pose.eye_y == 137 && pose.eye_x == 112 + d * 3);
                if (pose.axis_y < lowest)
                    lowest = pose.axis_y;
                if (pose.axis_y > highest)
                    highest = pose.axis_y;
            }
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            review_binocular_barrels(renderer, pose.eye_x, pose.eye_y, pose.axis_x, pose.axis_y, pose.radius, 5U);
            fill_rect(renderer, pose.far_hand.x, pose.far_hand.y, 2, 2, COLOR_SKIN);
            fill_rect(renderer, pose.near_hand.x, pose.near_hand.y, 2, 2, COLOR_SKIN);
            for (size_t y = 0U; y < 40U; y++)
                memcpy(reference[y], &renderer->pixels[(110U + y) * renderer->stride + 80U], sizeof(reference[y]));
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_binoculars(renderer, pose, d, COLOR_SKIN);
            for (size_t y = 0U; y < 40U; y++)
                assert(memcmp(reference[y], &renderer->pixels[(110U + y) * renderer->stride + 80U], sizeof(reference[y])) == 0);
        }
        assert(lowest == -8 && highest == -2);
        const binocular_gesture_t up = binocular_gesture(112, 150, d, focus, 1400U);
        const binocular_gesture_t down = binocular_gesture(112, 150, d, focus, 3000U);
        assert(up.axis_y == -2 && abs(up.axis_x) == 11 && down.axis_y == -8 && abs(down.axis_x) == 7);
        for (int y = 0; y <= 480; y += 20) {
            const binocular_gesture_t steep = binocular_gesture(112, 150, d, (building_clock_point_t){113, (int16_t)y}, 1400U);
            assert(abs(steep.axis_x) <= 13 && abs(steep.axis_y) <= 13 && steep.radius <= 13);
        }
    }
    (void)canvas;
    puts("Binocular C: pixel-exact shared optics, mirrored eye grip, six-pixel pivot, bounded steep/vertical targets");
}

static void test_selected_work_gestures(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    for (int direction = -1; direction <= 1; direction += 2) {
        const int x = 112, y = 150, target_x = x + direction * 8, target_y = y - 9;
        const hammer_gesture_t contact = hammer_gesture(x, y, direction, target_x, target_y, 520U);
        const hammer_gesture_t rebound = hammer_gesture(x, y, direction, target_x, target_y, 560U);
        const hammer_gesture_t settled = hammer_gesture(x, y, direction, target_x, target_y, 630U);
        assert(contact.impact && contact.hand_x + contact.handle_x == target_x && contact.hand_y - 4 == target_y);
        assert(!rebound.impact && rebound.hand_y == contact.hand_y - 1);
        assert(settled.hand_y == contact.hand_y);
        for (unsigned ms = 0U; ms < 880U; ms += 10U) {
            const hammer_gesture_t pose = hammer_gesture(x, y, direction, target_x, target_y, ms);
            const hammer_gesture_t next = hammer_gesture(x, y, direction, target_x, target_y, ms + 880U);
            assert(pose.hand_x == next.hand_x && pose.hand_y == next.hand_y && pose.handle_x == next.handle_x && pose.impact == next.impact);
        }
    }
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_REST;
    for (unsigned ms = 0U; ms <= 3200U; ms += 40U) {
        worker->state_elapsed_ms = ms;
        scene.state.elapsed_ms = ms;
        assert(!dangling_rest_pose(&scene, 0U));
        scene.state.elapsed_ms = ms + 1000U;
        assert(dangling_rest_pose(&scene, 0U));
        const building_clock_scene_snapshot_t before = scene;
        draw_worker(renderer, &scene, 0U, false);
        assert(memcmp(&before, &scene, sizeof(scene)) == 0);
    }
    worker->state_elapsed_ms = 0U;
    worker->state = BUILDING_CLOCK_WORKER_FINISH_JOB;
    worker->current_job_id = 0U;
    worker->carried_load_id = 0U;
    scene.state.jobs[0] = (building_clock_job_t){.kind = BUILDING_CLOCK_JOB_STAGE_MATERIAL,
                                                 .status = BUILDING_CLOCK_JOB_ACTIVE,
                                                 .subject = {.kind = BUILDING_CLOCK_JOB_SUBJECT_LOAD, .object_id = 0U},
                                                 .action_duration_ms = 900U,
                                                 .reserved_worker_id = 0U};
    scene.state.loads[0] = (building_clock_load_t){.status = BUILDING_CLOCK_LOAD_CARRIED, .carrier_worker_id = 0U, .quantity = 3U, .companion_load_id = BUILDING_CLOCK_INVALID_ID};
    assert(staging_work_pose(&scene, 0U));
    for (unsigned facing = 0U; facing < 2U; facing++) {
        worker->facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
        const int direction = facing == 0U ? 1 : -1;
        worker->state_elapsed_ms = 0U;
        const building_clock_point_t start = staging_load_position(&scene, 0U, 0U);
        assert(start.x == worker->position.x + direction * 6 && start.y == worker->position.y - 9);
        for (unsigned ms = 0U; ms <= 900U; ms += 30U) {
            worker->state_elapsed_ms = ms;
            const building_clock_scene_snapshot_t before = scene;
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_loads(renderer, &scene);
            draw_worker(renderer, &scene, 0U, false);
            assert(memcmp(&before, &scene, sizeof(scene)) == 0);
            assert(scene.state.loads[0].quantity == 3U && scene.state.loads[0].carrier_worker_id == 0U);
        }
        const building_clock_point_t finish = staging_load_position(&scene, 0U, 0U);
        assert(finish.x == worker->position.x - 3 && finish.y == worker->position.y - 7);
        assert(staging_load_position(&scene, 0U, 1U).x == worker->position.x + 4);
        building_clock_point_t previous = {0, 0};
        unsigned mask = 0U;
        for (unsigned ms = 0U; ms <= 1680U; ms += 20U) {
            const building_clock_point_t hand = draw_inspection_clipboard(renderer, 240, 240, direction, ms);
            const int tip_x = hand.x - direction * 3, tip_y = hand.y + 3;
            assert(tip_x >= 240 + direction * 5 - 1 && tip_x <= 240 + direction * 5 + 2);
            assert(tip_y >= 231 && tip_y <= 233);
            mask |= 1U << (unsigned)(tip_x - (240 + direction * 5 - 1));
            if (ms > 0U) {
                assert(abs(hand.x - previous.x) <= 1);
                assert(abs(hand.y - previous.y) <= 2); /* Return from third written line. */
            }
            previous = hand;
        }
        assert(mask == 15U);
    }
    /* A stationary suspended builder must never animate a helper's crank. */
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 2U;
    scene.state.workers[0].state = BUILDING_CLOCK_WORKER_OPERATE_MACHINERY;
    scene.state.workers[0].tended_builder_id = 1U;
    scene.state.workers[1].rope.moved_vertically = false;
    scene.state.elapsed_ms = 0U;
    const uint32_t idle_crank = draw_and_hash(renderer, canvas, &scene);
    scene.state.elapsed_ms = 660U;
    assert(draw_and_hash(renderer, canvas, &scene) == idle_crank);
    scene.state.workers[1].rope.moved_vertically = true;
    const uint32_t turning_crank = draw_and_hash(renderer, canvas, &scene);
    assert(turning_crank != idle_crank);
    scene.state.elapsed_ms = 110U;
    assert(draw_and_hash(renderer, canvas, &scene) != turning_crank);
    puts("Selected work: physical owned-kit staging/endpoints, smooth on-paper pen strokes, motion-only optional winch; read-only rendering");
}
