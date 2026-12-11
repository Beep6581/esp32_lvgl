/* Host-only W11. Repeat one 880 ms artwork cycle without running a job.
 * A is unmodified production art. B-H use its 6x3 hammer head, with a quick
 * accelerating strike, a hard contact stop and a separate spring rebound. */
static int hammer_study_lerp(int from, int to, unsigned progress) {
    return from + (to - from) * (int)progress / 1000;
}

static void hammer_study_arm(building_clock_surface_t* renderer, int x, int y, int direction, int shoulder, int hand_x, int hand_y, building_clock_draw_color_t uniform,
                             building_clock_draw_color_t sleeve, building_clock_draw_color_t skin) {
    const int elbow_x = (x + direction * shoulder + hand_x) / 2 + (shoulder > 0 ? direction : -direction);
    const int elbow_y = (y - 9 + hand_y) / 2 + 2;
    draw_limb(renderer, x + direction * shoulder, y - 9, elbow_x, elbow_y, uniform);
    draw_limb(renderer, elbow_x, elbow_y, hand_x, hand_y, sleeve);
    fill_rect(renderer, hand_x, hand_y, 2, 2, skin);
}

static void draw_hammer_study(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned variant, unsigned design) {
    /* Extra study rows all use B; only the rebound distance changes. */
    static const unsigned strengths[] = {1000U, 857U, 714U, 571U, 429U, 286U, 143U, 0U, 500U};
    const unsigned strength = variant >= 8U ? strengths[variant - 8U] : 1000U;
    if (variant >= 8U)
        variant = 1U;
    if (variant == 0U) {
        draw_worker_design(renderer, scene, 0U, false, design);
        return;
    }
    building_clock_worker_t* worker = &scene->state.workers[0];
    const int x = worker->position.x, y = worker->position.y;
    const int direction = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const bool suspended = worker->rope.phase == BUILDING_CLOCK_ROPE_WORK;
    const int tx = suspended ? worker->rope.work_position.x : x + direction * 8;
    const int ty = suspended ? worker->rope.work_position.y - 8 : y - 9;
    const unsigned cycle = variant == 6U ? 440U : 880U;
    const unsigned ms = (unsigned)(scene->state.elapsed_ms % cycle);
    const unsigned lift_end = variant == 6U ? 200U : variant == 4U ? 450U : 400U;
    const unsigned downswing = variant == 2U ? 100U : variant == 3U ? 140U : variant == 4U || variant == 6U ? 80U : 120U;
    const unsigned hit_end = lift_end + downswing;
    const unsigned contact_end = hit_end + 10U;
    const unsigned rebound_end = contact_end + 30U;
    const unsigned settle_end = rebound_end + (variant == 6U ? 40U : 70U);
    const int rebound = variant == 2U ? 1 : variant == 5U ? 3 : 2;
    const int high_x = 4, high_y = variant == 5U ? -17 : -15;
    /* At contact the reference-size handle points (2,-4), so the HEAD,
     * not the worker's fist, lands precisely on the fixture. */
    const int contact_x = (tx - x) * direction - 2;
    const int contact_y = ty - y + 4;
    const int rest_x = 5, rest_y = -10;
    int hx, hy, tool_dx;
    const bool hit = ms >= hit_end && ms < contact_end + 20U;
    if (ms < lift_end) {
        const unsigned p = ms * 1000U / lift_end;
        hx = hammer_study_lerp(rest_x, high_x, p);
        hy = hammer_study_lerp(rest_y, high_y, p);
        tool_dx = hammer_study_lerp(2, -3, p);
    } else if (ms < hit_end) {
        const unsigned p = (ms - lift_end) * 1000U / downswing;
        /* Velocity increases all the way to impact: no eased-out approach. */
        const unsigned swing = p * (p + 1000U) / 2000U;
        hx = hammer_study_lerp(high_x, contact_x, swing);
        hy = hammer_study_lerp(high_y, contact_y, swing);
        tool_dx = hammer_study_lerp(-3, 2, swing);
    } else if (ms < contact_end) {
        hx = contact_x;
        hy = contact_y;
        tool_dx = 2;
    } else if (ms < rebound_end) {
        const unsigned p = (ms - contact_end) * 1000U / (rebound_end - contact_end);
        hx = contact_x;
        hy = hammer_study_lerp(contact_y, contact_y - rebound, p);
        if (strength != 1000U)
            hy = contact_y - (int)((rebound * strength * p + 500000U) / 1000000U);
        tool_dx = 2;
    } else if (ms < settle_end) {
        const unsigned p = (ms - rebound_end) * 1000U / (settle_end - rebound_end);
        hx = contact_x;
        hy = hammer_study_lerp(contact_y - rebound, contact_y, p * p / 1000U);
        if (strength != 1000U)
            hy = contact_y - (int)((rebound * strength * (1000U - p * p / 1000U) + 500000U) / 1000000U);
        tool_dx = 2;
    } else {
        const unsigned p = (ms - settle_end) * 1000U / (cycle - settle_end);
        hx = hammer_study_lerp(contact_x, rest_x, p);
        hy = hammer_study_lerp(contact_y, rest_y, p);
        tool_dx = 2;
    }
    const int bx = x;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    draw_rope_equipment(renderer, scene, 0U);
    const building_clock_rope_t rope = worker->rope;
    worker->rope.phase = BUILDING_CLOCK_ROPE_NONE;
    worker_study_body(renderer, scene, design, bx, y);
    worker->rope = rope;
    const int rear_foot = suspended ? -4 : -3, front_foot = suspended ? 4 : 3;
    draw_limb(renderer, bx - direction, y - 5, x + direction * rear_foot, y - (suspended ? 2 : 0), uniform);
    draw_limb(renderer, bx + direction, y - 5, x + direction * front_foot, y, uniform);
    fill_rect(renderer, x + direction * rear_foot - 1, y - (suspended ? 2 : 0), 4, 2, COLOR_BOOTS);
    fill_rect(renderer, x + direction * front_foot - 1, y, 4, 2, COLOR_BOOTS);
    const int hand_x = x + direction * hx, hand_y = y + hy;
    int back_x = tx, back_y = ty + 2;
    if (variant == 7U) {
        back_x = hand_x - direction;
        back_y = hand_y + 2;
    }
    hammer_study_arm(renderer, bx, y, direction, -2, back_x, back_y, uniform, sleeve, skin);
    hammer_study_arm(renderer, bx, y, direction, 2, hand_x, hand_y, uniform, sleeve, skin);
    const int head_x = hand_x + direction * tool_dx, head_y = hand_y - 4;
    draw_limb(renderer, hand_x, hand_y, head_x, head_y, COLOR_BOOTS);
    fill_rect(renderer, head_x - 2, head_y - 2, 6, 3, COLOR_STEEL);
    fill_rect(renderer, hand_x, hand_y, 2, 2, skin);
    if (hit) {
        fill_rect(renderer, tx + direction * 3, ty - 2, 1, 1, COLOR_MASONRY_LIGHT);
        fill_rect(renderer, tx - direction * 2, ty + 3, 1, 1, COLOR_MASONRY_DARK);
    }
}

static void save_hammer_studies(const char* directory, unsigned rebound_rows) {
    const bool rebound_only = rebound_rows != 0U;
    const unsigned row_count = rebound_only ? rebound_rows : 8U;
    static const char* labels[8] = {"A CURRENT / REF", "B FAST + REBOUND", "C SHORT REBOUND", "D LONGER SWING", "E SNAP STRIKE", "F HIGH LIFT", "G TWO STRIKES", "H BRACED STRIKE"};
    static const char* rebound_labels[8] = {"A W11 B / 100%", "B REBOUND 86%", "C REBOUND 71%", "D REBOUND 57%", "E REBOUND 43%", "F REBOUND 29%", "G REBOUND 14%", "H NO REBOUND"};
    static const char* three_labels[3] = {"A 2 PIXELS 100%", "B 1 PIXEL 50%", "C NO REBOUND"};
    static const unsigned three_styles[3] = {8U, 16U, 15U};
    static const char* headings[4] = {"HARD HAT GROUND", "HARD HAT ROPE", "FLAT CAP GROUND", "FLAT CAP ROPE"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1184, 80 + (int)row_count * 144, 16, SDL_PIXELFORMAT_RGB565);
    SDL_Surface* stage = SDL_CreateRGBSurfaceWithFormat(0, 480, 480, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL && stage != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    building_clock_surface_t* actor_renderer = building_clock_sdl_surface_create(stage);
    assert(renderer != NULL && actor_renderer != NULL);
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    scene.state.worker_count = 1U;
    building_clock_worker_t* worker = &scene.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_HAMMER;
    worker->current_job_id = 0U;
    scene.state.used_job_slot_count = 1U;
    scene.state.jobs[0] = (building_clock_job_t){.kind = BUILDING_CLOCK_JOB_SECURE_SECTION, .status = BUILDING_CLOCK_JOB_ACTIVE, .reserved_worker_id = 0U, .action_duration_ms = 700U};
    for (unsigned frame = 0U; frame < 88U; frame++) {
        scene.state.elapsed_ms = frame * 10U;
        worker->state_elapsed_ms = frame * 10U;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER,
                  rebound_rows == 3U ? "W11 / SINGLE-HANDED B / A TWO PIXELS / B ONE PIXEL / C NO REBOUND"
                  : rebound_only     ? "W11 / SINGLE-HANDED B / REBOUND DISTANCE ONLY / A CURRENT B / H NO REBOUND"
                                     : "W11 / HAMMER REVISION / A REFERENCE SIZE / B LIFT + QUICK STRIKE / HARD CONTACT + SPRING REBOUND");
        draw_text(renderer, 10, 24, 1, COLOR_WORKER, "SAME SMALL HAMMER IN ALL ROWS / NATIVE + EXACT 4X / GROUND RIGHT + ROPE LEFT / GAMEPLAY UNCHANGED");
        for (unsigned group = 0U; group < 4U; group++)
            draw_text(renderer, 150 + (int)group * 240, 46, 1, COLOR_WORKER, headings[group]);
        for (unsigned variant = 0U; variant < row_count; variant++) {
            const int top = 80 + (int)variant * 144;
            draw_text(renderer, 8, top + 64, 1, COLOR_WORKER, rebound_rows == 3U ? three_labels[variant] : rebound_only ? rebound_labels[variant] : labels[variant]);
            for (unsigned group = 0U; group < 4U; group++) {
                const bool suspended = group % 2U != 0U;
                const int direction = suspended ? -1 : 1;
                worker->facing = suspended ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
                worker->rope.phase = suspended ? BUILDING_CLOCK_ROPE_WORK : BUILDING_CLOCK_ROPE_NONE;
                worker->rope.anchor = (building_clock_point_t){65, 110};
                worker->rope.work_position = (building_clock_point_t){(int16_t)(65 + direction * 8), 149};
                set_color(actor_renderer, COLOR_BACKGROUND);
                (void)building_clock_draw_clear(actor_renderer);
                if (!suspended)
                    fill_rect(actor_renderer, 49, 152, 34, 3, COLOR_STEEL_DARK);
                outline_rect(actor_renderer, (building_clock_rect_t){(int16_t)(65 + direction * 8 - 3), 139, 7U, 5U}, COLOR_STEEL_DARK);
                const building_clock_scene_snapshot_t before = scene;
                draw_hammer_study(actor_renderer, &scene, rebound_rows == 3U ? three_styles[variant] : rebound_only ? variant + 8U : variant, group < 2U ? 0U : 3U);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                SDL_Rect source = {47, 123, 38, 33};
                for (unsigned size = 0U; size < 2U; size++) {
                    const int scale = size == 0U ? 1 : 4;
                    SDL_Rect target = {154 + (int)group * 240 + (size == 0U ? 0 : 44), top + 120 - 33 * scale, 38 * scale, 33 * scale};
                    assert(SDL_BlitScaled(stage, &source, canvas, &target) == 0);
                }
            }
        }
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/hammer_%03u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(actor_renderer);
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(stage);
    SDL_FreeSurface(canvas);
    puts("Hammer studies: eight rows, reference-size hammer, fast strike/hard stop/rebound, 88 frames at 10 ms; read-only scene, no production changes");
}
