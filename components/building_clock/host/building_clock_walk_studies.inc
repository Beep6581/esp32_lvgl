/* Host-only walking studies. The worker's accepted head/torso are drawn by
 * the shared renderer; only these proposed limbs and body offsets differ. */
static void worker_study_body(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned design, int x, int y) {
    const building_clock_draw_rect_t original_clip = renderer->clip;
    const building_clock_point_t original_position = scene->worker_presentation_positions[0];
    building_clock_worker_t* worker = &scene->state.workers[0];
    const building_clock_worker_state_kind_t original_state = worker->state;
    const uint16_t original_edge = worker->reserved_edge_id;
    worker->state = BUILDING_CLOCK_WORKER_IDLE;
    worker->reserved_edge_id = BUILDING_CLOCK_INVALID_EDGE_ID;
    scene->worker_presentation_positions[0] = (building_clock_point_t){(int16_t)x, (int16_t)y};
    const building_clock_draw_rect_t parts[] = {{x - 9, y - 23, 19, 13}, {x - 3, y - 10, 7, 7}};
    const int scale = (int)renderer->scale;
    for (unsigned part = 0U; part < sizeof(parts) / sizeof(parts[0]); part++) {
        renderer->clip = (building_clock_draw_rect_t){parts[part].x * scale, parts[part].y * scale, parts[part].w * scale, parts[part].h * scale};
        draw_worker_design(renderer, scene, 0U, false, design);
    }
    renderer->clip = original_clip;
    scene->worker_presentation_positions[0] = original_position;
    worker->state = original_state;
    worker->reserved_edge_id = original_edge;
}

static void draw_walk_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    if (variant == 0U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    const unsigned frame = worker_frame(scene, &scene->state.workers[0], 0U);
    const int direction = scene->state.workers[0].facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int x = scene->worker_presentation_positions[0].x, y = scene->worker_presentation_positions[0].y;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    static const int8_t step_x[8] = {4, 2, 0, -2, -4, -1, 2, 4};
    static const int8_t step_y[8] = {0, 0, 0, 0, 0, -2, -3, -1};
    const unsigned rear = (frame + 4U) % 8U;
    int front_x = step_x[frame], front_y = step_y[frame];
    int rear_x = step_x[rear], rear_y = step_y[rear];
    int lean = 0, bob = 0;
    int hand_x = 5 - front_x / 2, hand_y = -6;
    int back_x = -4 + front_x / 2, back_y = -6;
    int elbow_x = 4, elbow_y = -8;
    int back_elbow_x = -4, back_elbow_y = -8;
    if (variant == 2U) {
        /* Small deliberate steps and relaxed elbows, close to the torso. */
        front_x = front_x * 2 / 3;
        rear_x = rear_x * 2 / 3;
        front_y /= 2;
        rear_y /= 2;
        hand_x = 4 - front_x / 2;
        back_x = -3 + front_x / 2;
        elbow_x = 3;
        back_elbow_x = -3;
    } else if (variant == 3U) {
        /* Forward intention without changing the route or actual speed. */
        lean = 1;
        hand_x = 5 - front_x;
        hand_y = -8;
        back_x = -3 + front_x;
        back_y = -7;
        elbow_x = 4;
        elbow_y = -10;
    } else if (variant == 4U) {
        /* Heavy boots: lift one knee, settle the torso on heel contact. */
        front_y = front_y * 4 / 3;
        rear_y = rear_y * 4 / 3;
        bob = frame == 0U || frame == 4U ? 1 : 0;
        hand_x = 5 - front_x / 2;
        hand_y = -4;
        back_y = -4;
        elbow_y = back_elbow_y = -6;
    } else if (variant == 5U) {
        /* A light, springy worker. Feet still land on the same real surface. */
        bob = frame == 2U || frame == 6U ? -2 : -1;
        hand_x = 5 - front_x;
        hand_y = -8;
        back_x = -4 + front_x;
        back_y = -8;
        elbow_y = back_elbow_y = -10;
    } else if (variant == 6U) {
        /* Quiet site foreman: hands clasped behind the back. */
        front_x = front_x * 3 / 4;
        rear_x = rear_x * 3 / 4;
        hand_x = back_x = -5;
        hand_y = back_y = -5;
        elbow_x = -1;
        elbow_y = -8;
        back_elbow_x = -5;
    } else if (variant == 7U) {
        /* Cheerful bent-elbow strut, not a drunken sideways wobble. */
        lean = 1;
        bob = frame == 1U || frame == 5U ? -1 : 0;
        hand_x = 6 - front_x / 2;
        hand_y = -10 + (frame < 4U ? 1 : 0);
        back_x = -4 + front_x / 2;
        back_y = -9;
        elbow_x = 5;
        elbow_y = -6;
        back_elbow_x = -5;
        back_elbow_y = -6;
    }
    const int body_x = x + direction * lean, body_y = y + bob;
    /* Rear limbs first; the shared torso masks the far shoulder/hip. */
    draw_limb(renderer, body_x - direction, body_y - 5, x + direction * (rear_x / 2 - 1), y - 3 + rear_y / 2, uniform);
    draw_limb(renderer, x + direction * (rear_x / 2 - 1), y - 3 + rear_y / 2, x + direction * rear_x, y + rear_y, uniform);
    fill_rect(renderer, x + direction * rear_x - 1, y + rear_y, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, body_x - direction * 2, body_y - 9, body_x + direction * back_elbow_x, body_y + back_elbow_y, uniform);
    draw_limb(renderer, body_x + direction * back_elbow_x, body_y + back_elbow_y, body_x + direction * back_x, body_y + back_y, sleeve);
    fill_rect(renderer, body_x + direction * back_x, body_y + back_y, 2, 2, skin);
    worker_study_body(renderer, scene, design, body_x, body_y);
    draw_limb(renderer, body_x + direction, body_y - 5, x + direction * (front_x / 2 + 1), y - 3 + front_y / 2, uniform);
    draw_limb(renderer, x + direction * (front_x / 2 + 1), y - 3 + front_y / 2, x + direction * front_x, y + front_y, uniform);
    fill_rect(renderer, x + direction * front_x - 1, y + front_y, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, body_x + direction * 2, body_y - 9, body_x + direction * elbow_x, body_y + elbow_y, uniform);
    draw_limb(renderer, body_x + direction * elbow_x, body_y + elbow_y, body_x + direction * hand_x, body_y + hand_y, sleeve);
    fill_rect(renderer, body_x + direction * hand_x, body_y + hand_y, 2, 2, skin);
}

static void save_walk_studies(const char* directory) {
    static const char* labels[8] = {"A CURRENT / REF", "B HEEL + TOE", "C COMPACT", "D PURPOSEFUL", "E HEAVY BOOTS", "F SPRINGY", "G HANDS BEHIND", "H JAUNTY"};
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
    static const char* headings[4] = {"HARD HAT RIGHT", "HARD HAT LEFT", "FLAT CAP RIGHT", "FLAT CAP LEFT"};
    for (unsigned frame = 0U; frame < 96U; frame++) {
        const uint32_t ms = frame * 30U;
        const int distance = (int)(ms / BUILDING_CLOCK_WALK_MS_PER_UNIT);
        scene.state.elapsed_ms = ms;
        worker->position = (building_clock_point_t){(int16_t)distance, 0};
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "W1 / NORMAL WALK / A ACTUAL REFERENCE + SEVEN HOST-ONLY STUDIES");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "EACH GROUP: NATIVE + EXACT 4X / CAMERA TRACKS WALKER / ACTUAL MOVEMENT SPEED AND DISTANCE-DRIVEN CADENCE");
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
                    draw_walk_study(renderer, &scene, variant, group < 2U ? 0U : 3U);
                    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                    (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/walk_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    puts("Walk studies: eight rows, both designs/facings at 1x/4x, 96 frames at 30 ms; scene read-only, gameplay unchanged");
}
