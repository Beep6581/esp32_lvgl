/* Focused follow-ups. Selected: E1 C, E2 D (narrow), M7 B, Q8 B (alongside H), W14 A.
 * These fixtures own their scene copies and never advance the simulation. */
static const remaining_study_t followup_studies[] = {
    {"E1", "Sling ropes attaching - accepted crane motion", 7000, {"BOTTOM UP QUICK", "TOP DOWN QUICK", "BOTTOM UP SLOW", "TOP DOWN SLOW", "BOTTOM STAGGER", "TOP STAGGER", "ENDS MEET"}},
    {"E2", "Narrower sling recoil - A is previous E2 B", 2400, {"MEDIUM SNAP", "SMALL SNAP", "TINY SNAP", "SMALL NO HOP", "SMALL SLOW", "SMALL QUICK", "SMALL STAGGER"}},
    {"M7", "Current eating - mouse color contrast", 1600, {"SLATE + PEACH", "LAVENDER + ROSE", "BROWN + CREAM", "CHARCOAL + CORAL", "BLUE GREY + IVORY", "WARM GREY + RUST", "PEARL + BERRY"}},
    {"Q8", "Current shoulder rub versus dangling feet", 4800, {"ONE FOOT SWING", "ALTERNATE FEET", "SLOW TOE LIFT", "EAGER BOOT SWING", "BOTH FEET TOGETHER", "HEEL AND TOE", "LAZY ALTERNATION"}},
    {"Q15", "Implemented binoculars - approved C comparison", 5600, {"APPROVED C STUDY"}},
    {"W14", "Writing with clipboard - new gestures", 3200, {"SHORT SMOOTH LINES", "QUICK NOTES", "LONG STROKE + LIFT", "TICK BOXES", "WRITE + CHECK", "UNDERLINE", "LOW BRACED BOARD"}},
};

static const remaining_study_t* find_followup_study(const char* id) {
    for (unsigned i = 0U; i < sizeof(followup_studies) / sizeof(followup_studies[0]); i++)
        if (strcmp(id, followup_studies[i].id) == 0)
            return &followup_studies[i];
    return NULL;
}

static uint16_t followup_rgb565(building_clock_draw_color_t c) {
    return (uint16_t)(((unsigned)c.r >> 3U) << 11U | ((unsigned)c.g >> 2U) << 5U | ((unsigned)c.b >> 3U));
}

static void review_released_sling(building_clock_surface_t* r, int side, unsigned variant, unsigned age) {
    /* A fixed analytical strand, not retained particles or a physics solver.
     * The release travels from the freed top toward the pallet attachment.
     * Fast elastic recoil precedes the slower downward settling. */
    static const struct {
        unsigned duration;
        int kick;
        unsigned waves;
        int wave_height;
        int lift;
        unsigned delay;
    } styles[] = {
        {0, 0, 0, 0, 0, 0},
        {400, 6, 1, 3, 3, 0},
        {640, 3, 1, 3, 3, 0},
        {520, 7, 3, 3, 3, 0},
        {560, 5, 2, 3, 3, 120},
        {480, -5, 2, 3, 3, 0},
        {760, 6, 4, 3, 3, 0},
        {680, 2, 0, 3, 0, 0},
        /* Follow-up A reproduces the original B exactly. B-H keep its
         * release shape but reduce lateral energy, not the rope length. */
        {400, 6, 1, 3, 3, 0},
        {400, 4, 1, 2, 3, 0},
        {400, 2, 1, 2, 3, 0},
        {400, 0, 1, 2, 3, 0},
        {400, 2, 1, 2, 0, 0},
        {520, 2, 1, 2, 3, 0},
        {320, 2, 1, 2, 3, 0},
        {400, 2, 1, 2, 3, 80},
    };
    const unsigned delay = side > 0 ? styles[variant].delay : 0U;
    const unsigned duration = styles[variant].duration;
    if (age >= duration + delay + 120U)
        return;
    const int bx = 112 + (side < 0 ? -8 : 7), by = 144;
    int last_x = bx, last_y = by;
    for (unsigned point = 1U; point <= 16U; point++) {
        const unsigned q = point * 1000U / 16U;
        const unsigned arrival = delay + (1000U - q) * 120U / 1000U;
        const unsigned elapsed = age > arrival ? age - arrival : 0U;
        const unsigned p = elapsed >= duration ? 1000U : elapsed * 1000U / duration;
        if (p == 1000U)
            break; /* The freed end has settled behind the pallet, top first. */
        const int remaining = 1000 - (int)p;
        const int recoil = crane_half_swing(p);
        const unsigned phase = p * styles[variant].waves;
        const int wave = (phase / 1000U % 2U == 0U ? 1 : -1) * crane_half_swing(phase % 1000U);
        const int bend = side * (styles[variant].kick * recoil + styles[variant].wave_height * wave) * (int)q / 1000000;
        const int x = bx + (112 - bx) * (int)q * remaining / 1000000 + bend;
        const int drop = 12 * (int)p * (int)p / 1000000;
        const int lift = styles[variant].lift * recoil / 1000;
        const int y = by - (12 - drop + lift) * (int)q / 1000;
        review_line(r, last_x, last_y, x, y, COLOR_ROPE);
        last_x = x;
        last_y = y;
    }
}

static void review_sling_release(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned variant, unsigned ms, bool compact) {
    building_clock_world_t* world = (building_clock_world_t*)s->world;
    world->platform_count = 1U;
    world->platforms[0] = (building_clock_platform_t){.x_start = 85, .x_end = 145, .surface_y = 150};
    world->crane_count = s->state.crane_count = 1U;
    world->cranes[0] = (building_clock_crane_layout_t){.base_position = {76, 151}, .home_hook_position = {112, 93}, .working_area = {76, 78, 124, 75}};
    building_clock_crane_t* crane = &s->state.cranes[0];
    const bool landed = ms >= 600U;
    const unsigned retract = ms <= 800U ? 0U : ms >= 1600U ? 800U : ms - 800U;
    crane->travel_y = 93;
    crane->hook_position = (building_clock_point_t){112, (int16_t)(landed ? 130 - (int)retract * 35 / 800 : 118 + (int)ms * 12 / 600)};
    crane->status = landed ? BUILDING_CLOCK_CRANE_RETURNING : BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION;
    crane->delivery_position = (building_clock_point_t){112, 130};
    crane->pickup_position = (building_clock_point_t){108, 130};
    crane->suspended_load_id = landed ? BUILDING_CLOCK_INVALID_ID : 0U;
    building_clock_load_t* load = &s->state.loads[0];
    load->status = landed ? BUILDING_CLOCK_LOAD_LANDED : BUILDING_CLOCK_LOAD_SUSPENDED;
    load->machinery_id = 0U;
    load->quantity = 3U;
    load->companion_load_id = BUILDING_CLOCK_INVALID_ID;
    load->position = (building_clock_point_t){112, (int16_t)(landed ? 139 : crane->hook_position.y + 9)};
    crane->load_released_ms = landed && variant == 0U && !compact ? 600U : 0U;
    crane->released_load_position = (building_clock_point_t){112, 139};
    crane->released_load_paired = false;
    draw_platforms(r, world);
    draw_machinery(r, s);
    draw_loads(r, s);
    if (landed && (variant != 0U || compact)) {
        if (compact && variant == 3U) {
            draw_released_crane_slings(r, load->position, false, ms - 600U);
        } else {
            const unsigned style = compact ? variant + 8U : variant;
            review_released_sling(r, -1, style, ms - 600U);
            review_released_sling(r, 1, style, ms - 600U);
        }
    }
}

static void review_mouse_palette(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned variant, unsigned view, unsigned ms) {
    review_animal_frame(r, s, 5U, 0U, view, ms);
    if (variant == 0U)
        return;
    /* Remap only the three actual mouse inks, after drawing the unchanged
     * shared M7 artwork. No new shape, whiskers, size, pose or shader. */
    static const building_clock_draw_color_t palettes[7][3] = {
        {{104, 112, 137, 255}, {247, 185, 157, 255}, {242, 229, 198, 255}}, {{175, 164, 195, 255}, {236, 119, 151, 255}, {248, 235, 213, 255}},
        {{145, 118, 102, 255}, {241, 212, 169, 255}, {229, 219, 194, 255}}, {{98, 91, 112, 255}, {245, 157, 151, 255}, {223, 225, 233, 255}},
        {{132, 155, 175, 255}, {244, 223, 184, 255}, {215, 225, 246, 255}}, {{184, 173, 155, 255}, {183, 99, 82, 255}, {246, 230, 197, 255}},
        {{220, 213, 204, 255}, {181, 108, 141, 255}, {147, 155, 212, 255}},
    };
    const uint16_t source[] = {followup_rgb565(COLOR_MOUSE_FUR), followup_rgb565(COLOR_MOUSE_PAWS), followup_rgb565(COLOR_MOUSE_WHISKERS)};
    uint16_t target[3];
    for (unsigned ink = 0U; ink < 3U; ink++)
        target[ink] = followup_rgb565(palettes[variant - 1U][ink]);
    assert(r->scale == 1U && r->cache == NULL);
    for (int y = 128; y < 151; y++) {
        for (int x = 86; x < 140; x++) {
            uint16_t* pixel = &r->pixels[(size_t)y * r->stride + (size_t)x];
            for (unsigned ink = 0U; ink < 3U; ink++) {
                if (*pixel == source[ink]) {
                    *pixel = target[ink];
                    break;
                }
            }
        }
    }
}

static void review_sling_growth(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned variant, unsigned ms) {
    /* All rows share an isolated rigging interval at the pickup point. A
     * still snaps on its ropes at lift-off; proposals grow them beforehand.
     * This review interval does not change any real job or hoist timing. */
    const unsigned virtual_ms = ms < 1500U ? ms : ms < 2100U ? 1500U : ms - 600U;
    const building_clock_draw_rect_t clip = r->clip;
    r->clip = (building_clock_draw_rect_t){0, 0, 0, 0};
    review_equipment_frame(r, s, 0U, 0U, virtual_ms);
    r->clip = clip;
    draw_platforms(r, s->world);
    draw_machinery(r, s);
    building_clock_load_t* load = &s->state.loads[0];
    const building_clock_load_status_t status = load->status;
    load->status = BUILDING_CLOCK_LOAD_UNUSED;
    draw_loads(r, s); /* Cable, hook, landing support, but not a second pallet. */
    load->status = status;
    unsigned progress = ms >= 2100U ? 1000U : 0U;
    if (variant == 0U)
        progress = crane_sling_progress(&s->state.cranes[0], s->state.elapsed_ms);
    const bool attaching = ms >= 1500U && ms < 2100U;
    const bool bottom = variant == 1U || variant == 3U || variant == 5U || variant == 7U;
    unsigned leading = progress;
    if (attaching && variant != 0U) {
        const unsigned age = ms - 1500U;
        const unsigned duration = variant <= 2U ? 300U : variant <= 4U || variant == 7U ? 600U : 450U;
        leading = age >= duration ? 1000U : age * 1000U / duration;
        progress = leading;
        if (variant == 5U || variant == 6U)
            progress = age <= 150U ? 0U : (age - 150U) * 1000U / 450U;
        if (variant == 7U)
            progress /= 2U;
    }
    const building_clock_crane_t* crane = &s->state.cranes[0];
    draw_suspended_crane_load(r, crane, load, progress, bottom);
    if (attaching && (variant == 5U || variant == 6U || variant == 7U)) {
        const building_clock_point_t top = {crane->hook_position.x, (int16_t)(crane->hook_position.y + 2)};
        const building_clock_point_t left = {(int16_t)(load->position.x - 8), (int16_t)(load->position.y + 5)};
        const building_clock_point_t right = {(int16_t)(load->position.x + 7), left.y};
        draw_crane_sling_strand(r, top, left, variant == 7U ? progress : leading, variant != 7U && bottom);
        if (variant == 7U)
            draw_crane_sling_strand(r, top, right, progress, false);
    }
}

static void review_dangling_feet(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned variant, unsigned design, unsigned ms) {
    if (variant == 1U) {
        s->state.elapsed_ms = ms + 1000U; /* A different rest start selects the accepted second pose. */
        review_worker_frame(r, s, 5U, 0U, design, ms);
        return;
    }
    if (variant == 0U) {
        review_worker_frame(r, s, 5U, 0U, design, ms);
        return;
    }
    const int x = 112, y = 150, d = s->state.workers[0].facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const building_clock_draw_color_t pants = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    const unsigned periods[] = {1600, 1600, 2400, 1200, 1800, 2000, 2400};
    const int amplitude = variant == 3U ? 2 : variant == 4U || variant == 6U ? 4 : 3;
    const int swing = review_triangle(ms, periods[variant - 1U], amplitude);
    const int other = variant == 2U || variant == 7U ? amplitude - swing : variant == 5U ? swing : 0;
    fill_rect(r, 77, 152, 81, 4, COLOR_STEEL);
    fill_rect(r, 77, 155, 81, 2, COLOR_STEEL_DARK);
    worker_study_body(r, s, design, x, y + 4);
    fill_rect(r, x - 4, y - 1, 9, 3, pants);
    for (int leg = -1; leg <= 1; leg += 2) {
        const int lift = leg > 0 ? swing : other;
        const int knee_x = x + d * leg * 3, knee_y = y + 4;
        const int ankle_x = knee_x + d * (variant == 6U ? lift / 2 : 1), ankle_y = y + 9 - lift;
        draw_limb(r, x + leg, y, knee_x, knee_y, pants);
        draw_limb(r, knee_x, knee_y, ankle_x, ankle_y, pants);
        fill_rect(r, ankle_x - 1, ankle_y, 4, 2, COLOR_BOOTS);
    }
    /* Both hands rest beside the hips, not on the shoulder. */
    draw_work_arm(r, x, y + 4, d, -2, x - d * 5, y + 1, pants, COLOR_WORKER, skin);
    draw_work_arm(r, x, y + 4, d, 2, x + d * 5, y + 1, pants, design == 0U ? COLOR_WORKER : COLOR_LADDER, skin);
    fill_rect(r, x - 6, y + 1, 3, 1, skin);
    fill_rect(r, x + 4, y + 1, 3, 1, skin);
}

static void review_writing(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned variant, unsigned design, unsigned ms) {
    if (variant == 0U) {
        review_worker_frame(r, s, 2U, 0U, design, ms);
        return;
    }
    const int x = 112, y = 150, d = s->state.workers[0].facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    fill_rect(r, 77, 152, 81, 3, COLOR_STEEL);
    const unsigned periods[] = {440, 320, 880, 640, 480, 560, 720};
    const unsigned period = periods[variant - 1U], phase = ms % period;
    const int board_x = x + d * 5 - 2, board_y = y - (variant == 7U ? 10 : 11);
    const int width = variant == 7U ? 7 : 6;
    int sx = review_triangle(ms, period, variant == 2U ? 2 : 3);
    int sy = (int)(ms / period % 3U), pen_lift = 0;
    if (variant == 3U) {
        sx = phase < 600U ? (int)phase * 3 / 600 : 3 - (int)(phase - 600U) * 3 / 280;
        pen_lift = phase >= 600U ? 2 : 0;
    } else if (variant == 4U) {
        sx = phase < 200U ? 0 : phase < 400U ? (int)(phase - 200U) / 200 : 1 + (int)(phase - 400U) * 2 / 240;
        sy = phase < 200U ? 1 + (int)phase / 100 : phase < 400U ? 3 : 3 - (int)(phase - 400U) * 2 / 240;
    } else if (variant == 5U && ms % 1600U >= 1120U) {
        sx = 1;
        sy = 0;
        pen_lift = 4;
    } else if (variant == 6U && ms / period % 4U == 3U) {
        sy = 4;
    }
    const int tip_x = board_x + 1 + sx, tip_y = board_y + 1 + sy - pen_lift;
    const int hand_x = tip_x + d * 3, hand_y = tip_y - 2;
    review_pose(r, s, design, x, y, 0, d * (hand_x - x), hand_y - y, 4, variant == 7U ? -4 : -7, 0);
    fill_rect(r, board_x, board_y, width, 8, COLOR_BOOTS);
    fill_rect(r, board_x + 1, board_y + 1, width - 2, 6, COLOR_WORKER);
    if (variant == 4U) {
        outline_rect(r, (building_clock_rect_t){(int16_t)(board_x + 1), (int16_t)(board_y + 2), 3, 3}, COLOR_STEEL_DARK);
    } else {
        for (int row = 0; row < sy && row < 3; row++)
            fill_rect(r, board_x + 1, board_y + 1 + row, 2 + row % 2, 1, COLOR_STEEL_DARK);
    }
    review_line(r, tip_x, tip_y, hand_x, hand_y, COLOR_ROPE);
    fill_rect(r, hand_x, hand_y, 2, 2, design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255});
    fill_rect(r, tip_x, tip_y, 1, 1, COLOR_MASONRY_DARK);
}

static uint8_t review_survey_target(const building_clock_scene_snapshot_t* s) {
    uint8_t best = BUILDING_CLOCK_INVALID_ID;
    int distance = INT_MAX;
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_digit_lifecycle_t phase = s->state.digits[digit].lifecycle;
        if (phase < BUILDING_CLOCK_DIGIT_FOUNDATION || phase > BUILDING_CLOCK_DIGIT_FINISHING)
            continue;
        const building_clock_point_t center = building_clock_rect_center(s->world->digit_work_areas[digit].envelope);
        const int candidate = abs(center.x - s->state.workers[0].position.x) + abs(center.y - s->state.workers[0].position.y);
        if (candidate < distance) {
            best = digit;
            distance = candidate;
        }
    }
    return best;
}

static void review_optics_disk(building_clock_surface_t* r, int x, int y, int radius, building_clock_draw_color_t color) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx * dx + dy * dy <= radius * radius + radius / 2)
                fill_rect(r, x + dx, y + dy, 1, 1, color);
        }
    }
}

static void review_binocular_barrels(building_clock_surface_t* r, int eye_x, int eye_y, int ux, int uy, int radius, unsigned style) {
    static const struct {
        int front_along, front_across, rear_along, rear_across;
    } layouts[] = {
        {-6, -3, -2, -1}, {-5, -2, -2, 0}, {-5, -3, -2, -1}, {-6, -2, -2, 0}, {-4, -4, -1, -1}, {-7, -3, -3, -1}, {-5, -3, -2, -1},
    };
    const int d = ux > 0 ? 1 : -1;
    /* A short common hinge joins the small eyepieces, not the objectives. */
    review_line(r, eye_x - d * 2, eye_y - 1, eye_x + d * 3, eye_y - 1, COLOR_STEEL);
    fill_rect(r, eye_x + d, eye_y - 2, 2, 2, COLOR_STEEL_DARK);
    for (unsigned pass = 0U; pass < 2U; pass++) {
        for (unsigned barrel = 0U; barrel < 2U; barrel++) {
            const bool far = barrel == 0U;
            const int ra = far ? layouts[style].rear_along : 0, rc = far ? layouts[style].rear_across : 0;
            const int fa = far ? layouts[style].front_along : 0, fc = far ? layouts[style].front_across : 0;
            const int rear_x = eye_x + d * (abs(ux) * ra - uy * rc) / radius;
            const int rear_y = eye_y + (uy * ra + abs(ux) * rc) / radius;
            const int front_x = eye_x + ux + d * (abs(ux) * fa - uy * fc) / radius;
            const int front_y = eye_y + uy + (uy * fa + abs(ux) * fc) / radius;
            if (pass == 0U) {
                for (int step = 0; step <= 10; step++) {
                    const int px = rear_x + (front_x - rear_x) * step / 10;
                    const int py = rear_y + (front_y - rear_y) * step / 10;
                    review_optics_disk(r, px, py, step < 5 ? 1 : 2, COLOR_STEEL_DARK);
                }
                continue;
            }
            /* Both bodies first, then both objectives: the near tube must
             * not paint over the far lens and merge everything into a cone. */
            review_optics_disk(r, rear_x, rear_y, 1, COLOR_STEEL);
            fill_rect(r, rear_x, rear_y, 1, 1, COLOR_BOOTS);
            const int lens_radius = style == 6U && far ? 2 : 3;
            review_optics_disk(r, front_x, front_y, lens_radius, COLOR_STEEL);
            review_optics_disk(r, front_x, front_y, lens_radius - 1, COLOR_CRANE_DARK);
            fill_rect(r, front_x, front_y - 1, 1, 1, COLOR_CRANE);
            fill_rect(r, front_x - d, front_y - 1, 1, 1, COLOR_WORKER);
        }
    }
}

static void review_round_binoculars(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned variant, unsigned design, unsigned ms) {
    const uint8_t target = review_survey_target(s);
    assert(target < BUILDING_CLOCK_DIGIT_COUNT);
    const building_clock_rect_t envelope = s->world->digit_work_areas[target].envelope;
    const int x = 112, y = 150, d = s->state.workers[0].facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int focus_x = d > 0 ? envelope.x + 7 : envelope.x + envelope.width - 7;
    const int focus_y = envelope.y + 8;
    const unsigned raised = ms < 600U ? ms * 1000U / 600U : ms < 4100U ? 1000U : ms < 4700U ? (4700U - ms) * 1000U / 600U : 0U;
    /* The shared idle sprite's eye is (x + facing, y - 13), below the brim.
     * Keep the old G anchor only for the before/after reference row. */
    const bool eye_aligned = variant >= 23U;
    const bool eyepiece_grip = variant >= 26U;
    const int forward = eye_aligned ? (int)(variant - (eyepiece_grip ? 25U : 23U)) : 0;
    const int eye_x = x + d * (eye_aligned ? 1 : 3), eye_y = y - 7 - (int)raised * (eye_aligned ? 6 : 9) / 1000;
    assert(!eye_aligned || raised != 1000U || (eye_x == x + d && eye_y == y - 13));
    const bool overlapping = variant >= 8U, arrangement = variant >= 16U;
    const int length = variant == 4U ? 7 : variant == 5U ? 12 : 10;
    const int dx = focus_x - eye_x, dy = focus_y - eye_y;
    const int scan = raised == 1000U ? review_triangle(ms - 600U, variant == 7U ? 3600U : 2600U, variant == 7U ? 4 : 2) - (variant == 7U ? 2 : 1) : 0;
    int ux = d * length, uy = dy * length / abs(dx) + scan;
    const int radius = overlapping || variant == 3U ? 3 : 2, spread = radius + 1;
    const int baseline_y = dy * length / abs(dx);
    const int radius_squared = length * length + baseline_y * baseline_y;
    int pivot_radius = length;
    if (overlapping) {
        /* Sine sampling slows naturally at each turn. The requested travel
         * is peak-to-peak logical pixels, before rounding to the pixel grid. */
        const unsigned travel = arrangement ? 6U : 14U - variant;
        const unsigned phase = ms >= 600U ? (ms - 600U) % 3200U * 2000U / 3200U : 0U;
        const int sine = (phase < 1000U ? 1 : -1) * crane_half_swing(phase % 1000U);
        const int sweep = ((sine + 1000) * (int)travel + 1000) / 2000 - (int)(travel / 2U);
        uy = baseline_y + sweep * (int)raised / 1000;
        /* Keep the same radius about the eyes, rather than translating or
         * stretching the barrels. The search is bounded by the short tube. */
        int horizontal = 0;
        while ((horizontal + 1) * (horizontal + 1) + uy * uy <= radius_squared)
            horizontal++;
        ux = d * horizontal;
        assert(horizontal * horizontal + uy * uy <= radius_squared);
        while ((pivot_radius + 1) * (pivot_radius + 1) <= radius_squared)
            pivot_radius++;
    }
    const int hand_x = eye_x + d * ((eyepiece_grip ? 1 : 2) + forward), hand_y = eye_y + (eyepiece_grip ? 0 : 3);
    const int knob = variant == 6U && raised == 1000U ? (int)(ms / 240U % 2U) : 0;
    review_pose(r, s, design, x, y, 0, d * (hand_x - x), hand_y - y + knob, d * (hand_x - x) - 2, hand_y - y + 1, 0);
    if (!eyepiece_grip)
        review_line(r, x + d * 2, y - 10, hand_x, hand_y + 3, COLOR_BOOTS);
    if (arrangement) {
        /* G's far eyepiece sits behind its local origin. Correct the pair's
         * visible center, not just the origin's nominal eye coordinate. */
        review_binocular_barrels(r, eye_x + d * forward, eye_y, ux, uy, pivot_radius, eye_aligned ? 5U : variant - 16U);
        const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
        if (eyepiece_grip)
            fill_rect(r, hand_x - d * 2, hand_y + 1, 2, 2, skin);
        fill_rect(r, hand_x, hand_y, 2, 2, skin);
        assert((focus_x - eye_x) * ux > 0);
        return;
    }
    const building_clock_draw_color_t rim = variant == 2U ? COLOR_WORKER : COLOR_STEEL;
    for (int side = -1; side <= 1; side += 2) {
        /* Objective spacing and tube axes rotate together. The smaller
         * eyepieces stay beside the eyes; the objectives aim at real work. */
        const bool far = side < 0;
        const int rear_x = overlapping ? eye_x - (far ? d : 0) : eye_x - side * uy * 2 / length;
        const int rear_y = overlapping ? eye_y - (far ? 1 : 0) : eye_y + side * d * 2;
        const int front_x = eye_x + ux + (overlapping ? (far ? (d * uy * 4 - ux * 2) / pivot_radius : 0) : -side * uy * spread / length);
        const int front_y = eye_y + uy + (overlapping ? (far ? (-abs(ux) * 4 - uy * 2) / pivot_radius : 0) : side * d * spread);
        for (int step = 0; step <= length; step++) {
            const int px = rear_x + (front_x - rear_x) * step / length;
            const int py = rear_y + (front_y - rear_y) * step / length;
            review_optics_disk(r, px, py, step < length / 2 ? 1 : radius - 1, COLOR_STEEL_DARK);
        }
        review_optics_disk(r, rear_x, rear_y, 1, COLOR_BOOTS);
        review_optics_disk(r, front_x, front_y, radius, rim);
        review_optics_disk(r, front_x, front_y, radius - 1, COLOR_CRANE_DARK);
        fill_rect(r, front_x, front_y - 1, 1, 1, COLOR_CRANE);
        fill_rect(r, front_x - d, front_y - 1, 1, 1, COLOR_WORKER);
    }
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    fill_rect(r, hand_x, hand_y + knob, 2, 2, skin);
    assert((focus_x - eye_x) * ux > 0);
}

static void review_survey_equipment(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned variant, unsigned view, unsigned ms) {
    building_clock_world_t* world = (building_clock_world_t*)s->world;
    building_clock_worker_t* worker = &s->state.workers[0];
    const unsigned design = view == 0U ? 0U : 3U;
    const int x = 112, y = 150, target_side = view == 0U ? 1 : -1;
    world->digit_work_areas[0].envelope = (building_clock_rect_t){(int16_t)(target_side > 0 ? 140 : 6), (int16_t)(variant >= 8U ? 110 : 122), 78, 144};
    world->digit_work_areas[1].envelope = (building_clock_rect_t){(int16_t)(target_side > 0 ? 6 : 140), 122, 78, 144};
    s->state.digits[0].lifecycle = BUILDING_CLOCK_DIGIT_STRUCTURE;
    s->state.digits[1].lifecycle = BUILDING_CLOCK_DIGIT_STABLE;
    const uint8_t target = review_survey_target(s);
    assert(target == 0U); /* A stable numeral on the other side is not a target. */
    const building_clock_point_t center = building_clock_rect_center(world->digit_work_areas[target].envelope);
    const int d = center.x < x ? -1 : 1;
    worker->facing = d > 0 ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
    /* A cropped edge of full-size digit masonry, never a miniaturized numeral. */
    building_clock_rect_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
    const uint8_t count = building_clock_section_visible_bricks(world->digit_work_areas[target].envelope, 8U, BUILDING_CLOCK_SECTION_TOP_BEAM, bricks);
    for (uint8_t brick = 0U; brick < count; brick++)
        draw_masonry_brick(r, bricks[brick], COLOR_MASONRY);
    const int edge = d > 0 ? 116 : 108;
    fill_rect(r, d > 0 ? 77 : edge, 152, d > 0 ? edge - 76 : 81 - (edge - 77), 4, COLOR_STEEL);
    if (variant == 35U) {
        worker->state = BUILDING_CLOCK_WORKER_WATCH;
        worker->state_elapsed_ms = ms;
        worker->observed_digit_id = target;
        draw_worker_design(r, s, 0U, false, design);
        return;
    }
    if (variant == 0U) {
        review_worker_frame(r, s, 12U, 0U, design, ms);
        return;
    }
    if (variant >= 8U) {
        review_round_binoculars(r, s, variant - 7U, design, ms);
        return;
    }
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    const unsigned extension = ms < 800U ? ms * 1000U / 800U : ms < 4000U ? 1000U : ms < 4800U ? (4800U - ms) * 1000U / 800U : 0U;
    if (variant <= 3U) {
        const int hand_x = x + d * 7, hand_y = y - 16;
        const int length = 4 + (int)extension * 30 / 1000;
        const int swing = ms < 2400U ? (review_triangle(ms, 800U, 4) - 2) * (2400 - (int)ms) / 2400 : 0;
        const int bob_x = hand_x + swing, bob_y = hand_y + length;
        const bool steady = variant == 2U && ms >= 1600U && ms < 3000U;
        review_pose(r, s, design, x, y, variant == 3U ? 1 : 0, 7, -16, steady ? 7 : 4, steady ? -5 : -7, 0);
        review_line(r, hand_x, hand_y, bob_x, bob_y, COLOR_ROPE);
        fill_rect(r, bob_x - 1, bob_y, 3, 3, COLOR_STEEL);
        fill_rect(r, bob_x, bob_y + 3, 1, 1, COLOR_WORKER);
        fill_rect(r, hand_x - 2, hand_y - 1, 4, 2, COLOR_BOOTS);
        if (steady)
            fill_rect(r, hand_x - 1, y - 5, 3, 2, skin);
        if (variant == 3U && ms >= 1200U && ms < 3600U)
            fill_rect(r, x + d * 3, y - 15, 2, 1, COLOR_BOOTS); /* Squint along the line. */
        return;
    }
    unsigned raised = ms < 600U ? ms * 1000U / 600U : ms < 4100U ? 1000U : ms < 4700U ? (4700U - ms) * 1000U / 600U : 0U;
    const bool pointing = variant == 7U && ms >= 2400U && ms < 3400U;
    if (pointing)
        raised = 250U;
    const int scan = variant == 6U && raised == 1000U ? review_triangle(ms - 600U, 1800U, 2) - 1 : 0;
    const int tool_x = x + d * (4 + (int)raised * 3 / 1000), tool_y = y - 7 - (int)raised * 9 / 1000 + scan;
    const int focus = variant == 5U && raised == 1000U ? (int)(ms / 240U % 2U) : 0;
    review_pose(r, s, design, x, y, 0, pointing ? 11 : d * (tool_x - x), pointing ? -14 : tool_y - y + focus + 2, d * (tool_x - x) - 2, tool_y - y + 3, 0);
    /* Two short barrels and pale blue objective lenses, at native pixel size. */
    const int left = d > 0 ? tool_x - 2 : tool_x - 5, lens_x = d > 0 ? tool_x + 2 : tool_x - 5;
    review_line(r, x + d * 2, y - 11, tool_x, tool_y + 4, COLOR_BOOTS);
    fill_rect(r, left, tool_y - 2, 8, 3, COLOR_STEEL_DARK);
    fill_rect(r, left, tool_y + 2, 8, 3, COLOR_STEEL_DARK);
    fill_rect(r, tool_x - 1, tool_y, 3, 2, COLOR_BOOTS);
    fill_rect(r, lens_x, tool_y - 2, 2, 3, COLOR_CRANE);
    fill_rect(r, lens_x, tool_y + 2, 2, 3, COLOR_CRANE);
    fill_rect(r, tool_x, tool_y + 3 + focus, 2, 2, skin);
    assert((worker->facing == BUILDING_CLOCK_FACING_RIGHT) == (center.x >= x));
}

static void review_followup_frame(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, const char* id, unsigned variant, unsigned view, unsigned ms) {
    const unsigned design = view == 0U ? 0U : 3U;
    if (strcmp(id, "E1") == 0)
        review_sling_growth(r, s, variant, ms);
    else if (strcmp(id, "E2") == 0)
        review_sling_release(r, s, variant, ms, true);
    else if (strcmp(id, "M7") == 0)
        review_mouse_palette(r, s, variant, view, ms);
    else if (strcmp(id, "Q8") == 0)
        review_dangling_feet(r, s, variant, design, ms);
    else if (strcmp(id, "Q15") == 0)
        review_survey_equipment(r, s, variant == 0U ? 35U : 34U, view, ms);
    else
        review_writing(r, s, variant, design, ms);
}
