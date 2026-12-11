/* Host-only W9: proposed limbs over the same recorded descent and ascent.
 * Cycles follow rope distance, so pausing or reversing motion remains coherent. */
static void draw_rope_travel_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    if (variant == 0U || variant == 6U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    building_clock_worker_t* worker = &scene->state.workers[0];
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const bool ascending = worker->rope.phase == BUILDING_CLOCK_ROPE_ASCEND;
    const unsigned beat = (unsigned)(abs(worker->position.y - worker->rope.anchor.y) / 3) % 8U;
    static const int8_t pull[8] = {0, 1, 2, 3, 4, 3, 2, 1};
    const int stroke = pull[beat];
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    draw_rope_equipment(renderer, scene, 0U);
    const building_clock_rope_t rope = worker->rope;
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    worker_study_body(renderer, scene, design, x, y);
    worker->rope = rope;
    int front_x = 1, front_y = ascending ? -17 + stroke : -13;
    int elbow_x = 5, elbow_y = -11;
    int back_x = -2, back_y = -7, back_elbow_x = -4, back_elbow_y = -8;
    int front_knee_x = 5, front_knee_y = -4, front_foot_x = 4, front_foot_y = 0;
    int rear_knee_x = -5, rear_knee_y = -5, rear_foot_x = -4, rear_foot_y = -2;
    if (variant == 2U) {
        front_x = 2;
        back_x = -2;
        front_y = -18 + stroke;
        back_y = -14 - stroke;
        back_elbow_y = -11;
        front_knee_y = -4 - stroke / 2;
        front_foot_y = -stroke / 2;
        rear_knee_y = -6 + stroke / 2;
        rear_foot_y = -2 + stroke / 2;
    } else if (variant == 3U) {
        front_x = 5;
        front_y = -8 + (ascending ? stroke % 2 : 0);
        elbow_y = -6;
        back_x = -1;
        back_y = -15;
        back_elbow_y = -12;
        front_knee_x = 6;
        front_knee_y = -6;
        front_foot_x = 7;
        front_foot_y = -2;
        rear_knee_x = 2;
        rear_knee_y = -5;
        rear_foot_x = 3;
        rear_foot_y = 0;
    } else if (variant == 4U) {
        front_x = 2;
        back_x = -2;
        front_y = -15;
        back_y = -13;
        back_elbow_y = -11;
        front_knee_x = 3;
        front_knee_y = -8 + stroke;
        front_foot_x = 2;
        front_foot_y = -5 + stroke;
        rear_knee_y = -3;
        rear_foot_y = 1;
        /* A visible stirrup links the moving boot to the real harness. */
        draw_limb(renderer, x, y - 5, x + direction * front_foot_x, y + front_foot_y, COLOR_ROPE);
        draw_limb(renderer, x + direction * front_foot_x - 2, y + front_foot_y + 2, x + direction * front_foot_x + 2, y + front_foot_y + 2, COLOR_ROPE);
    } else if (variant == 5U) {
        front_x = 1;
        back_x = -1;
        front_y = -15 + stroke / 2;
        back_y = -13 - stroke / 2;
        elbow_x = 3;
        back_elbow_x = -3;
        back_elbow_y = -11;
        front_knee_x = 3;
        rear_knee_x = -3;
        front_foot_x = 2;
        rear_foot_x = -2;
        front_foot_y = -2 + stroke / 2;
        rear_foot_y = -stroke / 2;
    } else if (variant == 7U) {
        static const int8_t reel_x[4] = {5, 6, 5, 4};
        static const int8_t reel_y[4] = {-10, -9, -8, -9};
        front_x = reel_x[beat % 4U];
        front_y = reel_y[beat % 4U];
        elbow_y = -6;
        back_x = 3;
        back_y = -9;
        front_knee_y = -5;
        front_foot_y = -2;
        rear_foot_y = -1;
    }
    draw_limb(renderer, x - direction, y - 5, x + direction * rear_knee_x, y + rear_knee_y, uniform);
    draw_limb(renderer, x + direction * rear_knee_x, y + rear_knee_y, x + direction * rear_foot_x, y + rear_foot_y, uniform);
    fill_rect(renderer, x + direction * rear_foot_x - 1, y + rear_foot_y, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, x + direction, y - 5, x + direction * front_knee_x, y + front_knee_y, uniform);
    draw_limb(renderer, x + direction * front_knee_x, y + front_knee_y, x + direction * front_foot_x, y + front_foot_y, uniform);
    fill_rect(renderer, x + direction * front_foot_x - 1, y + front_foot_y, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, x, y - 5, x + direction * front_x, y + front_y, COLOR_ROPE);
    fill_rect(renderer, x - 1, y - 8, 3, 5, COLOR_STEEL);
    carry_study_arm(renderer, x, y, direction, -2, back_elbow_x, back_elbow_y, back_x, back_y, uniform, sleeve, skin);
    carry_study_arm(renderer, x, y, direction, 2, elbow_x, elbow_y, front_x, front_y, uniform, sleeve, skin);
}

static void test_selected_rope_travel(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    worker->rope.anchor = (building_clock_point_t){65, 150};
    static const int strokes[8] = {0, 1, 2, 3, 4, 3, 2, 1};
    for (unsigned up = 0U; up < 2U; up++) {
        worker->rope.phase = up == 0U ? BUILDING_CLOCK_ROPE_DESCEND : BUILDING_CLOCK_ROPE_ASCEND;
        assert(rope_long_pull_pose(worker));
        for (unsigned cap = 0U; cap < 2U; cap++) {
            worker->incarnation = (uint8_t)cap;
            for (unsigned facing = 0U; facing < 2U; facing++) {
                worker->facing = facing == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                for (unsigned sample = 0U; sample < 24U; sample++) {
                    const unsigned distance = up == 0U ? sample : 23U - sample;
                    worker->position = (building_clock_point_t){65, (int16_t)(174U + distance)};
                    scene.worker_presentation_positions[0] = worker->position;
                    const int stroke = strokes[(24U + distance) / 3U % 8U];
                    assert(rope_pull_stroke(worker) == stroke);
                    const building_clock_scene_snapshot_t before = scene;
                    const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    assert(hash == draw_and_hash(renderer, canvas, &scene));
                    scene.state.elapsed_ms += 50U;
                    assert(hash == draw_and_hash(renderer, canvas, &scene));
                    const int hand_y = worker->position.y - 19 + stroke * 2;
                    const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + hand_y * canvas->pitch);
                    const building_clock_draw_color_t skin = cap == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
                    assert(row[65] == SDL_MapRGBA(canvas->format, skin.r, skin.g, skin.b, skin.a));
                }
            }
        }
    }
    worker->state = BUILDING_CLOCK_WORKER_WAIT;
    assert(!rope_long_pull_pose(worker));
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    worker->rope.phase = BUILDING_CLOCK_ROPE_WORK;
    assert(!rope_long_pull_pose(worker));
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    assert(!rope_long_pull_pose(worker));
    puts("Rope G: both hats/facings, ascent/descent, fixed stroke vectors, position-driven read-only replay; ladder/work/wait poses preserved");
}
