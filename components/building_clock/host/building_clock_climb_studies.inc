/* Host-only ladder studies. Rung contacts use actual world height rather than
 * a free-running arm cycle, so ascent and descent reverse naturally. */
static int climb_study_rung(int world_y, int offset) {
    const int value = world_y + offset - 3;
    int rung = value / 7;
    if (value < 0 && value % 7 != 0)
        rung--;
    return rung * 7 + 3 - world_y;
}

static void draw_climb_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design, bool descending) {
    if (variant == 0U) {
        draw_worker_study(renderer, scene, 0U, false, design, CLIMB_REFERENCE_STUDY);
        return;
    }
    if (variant == 1U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    const building_clock_worker_t* worker = &scene->state.workers[0];
    const int world_y = worker->position.y;
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    int hand_left = climb_study_rung(world_y, -13);
    int hand_right = climb_study_rung(world_y, -9);
    int foot_left = climb_study_rung(world_y, 4);
    int foot_right = climb_study_rung(world_y, 0);
    int body_dx = 0, body_dy = 0;
    int hand_left_x = -4, hand_right_x = 4;
    int elbow_left_x = -6, elbow_right_x = 6;
    int foot_left_x = -3, foot_right_x = 3;
    int knee_left_x = -5, knee_right_x = 5;
    if (variant == 2U) {
        /* Opposite hand/foot advances: stronger diagonal silhouette. */
        foot_left = climb_study_rung(world_y, 0);
        foot_right = climb_study_rung(world_y, 4);
        elbow_left_x = -7;
        elbow_right_x = 7;
    } else if (variant == 3U) {
        /* Stagger all four changes instead of moving two limbs together. */
        hand_left = climb_study_rung(world_y, -14);
        hand_right = climb_study_rung(world_y, -12);
        foot_left = climb_study_rung(world_y, 2);
        foot_right = climb_study_rung(world_y, 0);
        elbow_left_x = -5;
        elbow_right_x = 5;
    } else if (variant == 4U) {
        foot_left = climb_study_rung(world_y, 1);
        foot_right = climb_study_rung(world_y, -3);
        knee_left_x = -7;
        knee_right_x = 7;
    } else if (variant == 5U) {
        /* Side-on, hugging the ladder instead of facing the spectator. */
        body_dx = 3;
        hand_left_x = -3;
        hand_right_x = 3;
        elbow_left_x = -1;
        elbow_right_x = 5;
        foot_left_x = -2;
        foot_right_x = 2;
        knee_left_x = 1;
        knee_right_x = 4;
    } else if (variant == 6U) {
        /* Both arms pull, then the boots follow to the next pair of rungs. */
        hand_right = hand_left;
        foot_right = foot_left;
        body_dy = (world_y % 7) < 3 ? 1 : 0;
        elbow_left_x = -7;
        elbow_right_x = 7;
    } else if (variant == 7U) {
        hand_left_x = -3;
        hand_right_x = 3;
        elbow_left_x = -5;
        elbow_right_x = 5;
        knee_left_x = -4;
        knee_right_x = 4;
    }
    if (descending) {
        /* Reach downward first; ascent reaches up before moving a boot. */
        hand_left += 1;
        hand_right += 1;
    }
    const int bx = x + body_dx, by = y + body_dy;
    worker_study_body(renderer, scene, design, bx, by);
    if (variant == 7U) {
        /* Back-facing head and overalls: keep the selected cap silhouette. */
        fill_rect(renderer, bx + 4, by - 12, 2, 2, COLOR_BACKGROUND);
        fill_rect(renderer, bx - 6, by - 12, 2, 2, COLOR_BACKGROUND);
        fill_rect(renderer, bx - 2, by - 13, 5, 4, skin);
        fill_rect(renderer, bx - 2, by - 10, 5, 5, uniform);
        fill_rect(renderer, bx - 2, by - 9, 1, 4, sleeve);
        fill_rect(renderer, bx + 2, by - 9, 1, 4, sleeve);
    }
    const int elbow_left_y = (by - 9 + y + hand_left) / 2 + 2;
    const int elbow_right_y = (by - 9 + y + hand_right) / 2 + 2;
    draw_limb(renderer, bx - 2, by - 9, x + elbow_left_x, elbow_left_y, uniform);
    draw_limb(renderer, x + elbow_left_x, elbow_left_y, x + hand_left_x, y + hand_left, sleeve);
    fill_rect(renderer, x + hand_left_x, y + hand_left, 2, 2, skin);
    draw_limb(renderer, bx + 2, by - 9, x + elbow_right_x, elbow_right_y, uniform);
    draw_limb(renderer, x + elbow_right_x, elbow_right_y, x + hand_right_x, y + hand_right, sleeve);
    fill_rect(renderer, x + hand_right_x, y + hand_right, 2, 2, skin);
    const int knee_left_y = (by - 5 + y + foot_left) / 2 - 1;
    const int knee_right_y = (by - 5 + y + foot_right) / 2 - 1;
    draw_limb(renderer, bx - 1, by - 5, x + knee_left_x, knee_left_y, uniform);
    draw_limb(renderer, x + knee_left_x, knee_left_y, x + foot_left_x, y + foot_left, uniform);
    fill_rect(renderer, x + foot_left_x - 1, y + foot_left - 1, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, bx + 1, by - 5, x + knee_right_x, knee_right_y, uniform);
    draw_limb(renderer, x + knee_right_x, knee_right_y, x + foot_right_x, y + foot_right, uniform);
    fill_rect(renderer, x + foot_right_x - 1, y + foot_right - 1, 4, 2, COLOR_BOOTS);
}

static void save_climb_studies(const char* directory) {
    static const char* labels[8] = {"A ORIGINAL / REF", "B RUNG GRIP", "C DIAGONAL", "D THREE POINT", "E HIGH KNEES", "F CLOSE IN", "G PULL + STEP", "H BACK VIEW"};
    static const char* headings[4] = {"HARD HAT UP", "HARD HAT DOWN", "FLAT CAP UP", "FLAT CAP DOWN"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1184, 1232, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    world.navigation.edge_count = 1U;
    world.navigation.node_count = 2U;
    world.navigation.nodes[0].position = (building_clock_point_t){0, 0};
    world.navigation.nodes[1].position = (building_clock_point_t){0, 480};
    world.navigation.edges[0] = (building_clock_nav_edge_t){.from_node_id = 0U, .to_node_id = 1U, .kind = BUILDING_CLOCK_NAV_EDGE_CLIMB, .source_kind = BUILDING_CLOCK_NAV_SOURCE_LADDER};
    world.ladder_count = 1U;
    world.ladders[0] = (building_clock_ladder_t){.x = 0, .top_y = 0, .bottom_y = 480};
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    worker->reserved_edge_id = 0U;
    for (unsigned frame = 0U; frame < 112U; frame++) {
        const uint32_t ms = frame * 30U;
        /* Matches CLIMB_MS_PER_COST_UNIT in building_clock_simulation.c for a
         * real vertical edge whose cost is its height. No speed adjustment. */
        const int distance = (int)(ms / 20U);
        scene.state.elapsed_ms = ms;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W2 / LADDER CLIMB / A ACTUAL REFERENCE + SEVEN HOST-ONLY STUDIES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "NATIVE + EXACT 4X / CAMERA TRACKS CLIMBER / SAME LADDER, RUNG SPACING AND CLIMB SPEED");
        for (unsigned group = 0U; group < 4U; group++)
            draw_text(renderer, 150 + (int)group * 240, 46, 1, COLOR_WORKER, headings[group]);
        for (unsigned variant = 0U; variant < 8U; variant++) {
            const int top = 64 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, labels[variant]);
            for (unsigned group = 0U; group < 4U; group++) {
                const bool descending = group % 2U != 0U;
                worker->current_node_id = descending ? 0U : 1U;
                worker->reserved_destination_node_id = descending ? 1U : 0U;
                worker->position = (building_clock_point_t){0, (int16_t)(252 + (descending ? distance : -distance))};
                worker->facing = variant == 5U || group >= 2U ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    const int x = (174 + (int)group * 240 + (size == 0U ? 0 : 90)) / scale;
                    const int y = (top + 116) / scale;
                    (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                    fill_rect(renderer, x - 4, y - 26, 2, 32, COLOR_LADDER);
                    fill_rect(renderer, x + 3, y - 26, 2, 32, COLOR_LADDER);
                    for (int rung = -26; rung <= 4; rung++) {
                        if ((worker->position.y + rung - 3) % 7 == 0)
                            fill_rect(renderer, x - 3, y + rung, 7, 2, COLOR_LADDER);
                    }
                    scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)x, (int16_t)y};
                    const building_clock_scene_snapshot_t before = scene;
                    draw_climb_study(renderer, &scene, variant, group < 2U ? 0U : 3U, descending);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/climb_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Climb studies: eight rows, both designs/directions at 1x/4x, 112 frames at 30 ms; scene read-only, gameplay unchanged");
}

static void test_selected_climb(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    world.ladder_count = 1U;
    world.ladders[0] = (building_clock_ladder_t){.x = 65, .top_y = 17, .bottom_y = 311};
    world.navigation.node_count = 2U;
    world.navigation.edge_count = 1U;
    world.navigation.nodes[0].position = (building_clock_point_t){65, 17};
    world.navigation.nodes[1].position = (building_clock_point_t){65, 311};
    building_clock_nav_edge_t* edge = &world.navigation.edges[0];
    *edge = (building_clock_nav_edge_t){.from_node_id = 0U, .to_node_id = 1U, .kind = BUILDING_CLOCK_NAV_EDGE_CLIMB, .source_kind = BUILDING_CLOCK_NAV_SOURCE_LADDER};
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    worker->reserved_edge_id = 0U;
    climbing_ladder_t ladder;
    assert(climbing_ladder(&scene, worker, &ladder));
    assert(ladder.x == 65 && ladder.first_rung == 20 && ladder.last_rung == 307);
    for (int height = 17; height <= 311; height++) {
        for (int offset = -13; offset <= 4; offset++) {
            const int rung = height + climbing_rung(&ladder, height, offset);
            assert(rung >= ladder.first_rung && rung <= ladder.last_rung);
            assert((rung - ladder.first_rung) % 7 == 0);
        }
    }
    for (unsigned cap = 0U; cap < 2U; cap++) {
        worker->incarnation = (uint8_t)cap;
        for (unsigned down = 0U; down < 2U; down++) {
            worker->current_node_id = down ? 0U : 1U;
            worker->reserved_destination_node_id = down ? 1U : 0U;
            for (int height = 17; height <= 311; height += 7) {
                worker->position.y = (int16_t)height;
                const building_clock_scene_snapshot_t before = scene;
                const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                assert(hash == draw_and_hash(renderer, canvas, &scene));
            }
        }
    }
    worker->position.y = 150;
    const uint32_t permanent = draw_and_hash(renderer, canvas, &scene);
    world.temp_attachment_set_count = 1U;
    world.temp_attachment_sets[0] = (building_clock_temp_attachment_set_t){.kind = BUILDING_CLOCK_TEMP_STRUCTURE_LADDER, .anchor_count = 2U, .anchors = {{65, 17}, {65, 311}}};
    edge->kind = BUILDING_CLOCK_NAV_EDGE_TEMP_CONNECTION;
    edge->temp_attachment_set_id = 0U;
    assert(!climbing_ladder(&scene, worker, &ladder));
    scene.state.temp_structures[0] = (building_clock_temp_structure_t){.status = BUILDING_CLOCK_TEMP_STRUCTURE_ACTIVE, .attachment_set_id = 0U, .progress_per_mille = 1000U};
    assert(climbing_ladder(&scene, worker, &ladder));
    assert(permanent == draw_and_hash(renderer, canvas, &scene));
    world.temp_attachment_sets[0].kind = BUILDING_CLOCK_TEMP_STRUCTURE_SCAFFOLD;
    assert(climbing_ladder(&scene, worker, &ladder) && ladder.first_rung == 21);
    worker->rope.phase = BUILDING_CLOCK_ROPE_DESCEND;
    assert(!climbing_ladder(&scene, worker, &ladder));
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    assert(!climbing_ladder(&scene, worker, &ladder));
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    worker->reserved_edge_id = BUILDING_CLOCK_INVALID_EDGE_ID;
    assert(!climbing_ladder(&scene, worker, &ladder));
    puts("Climb B: real permanent/temporary rungs, endpoint limits, both caps/directions, replay and rope exclusion passed");
}
