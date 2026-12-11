/* Animal studies retain the approved faces, colors, size and flipped climbing
 * tails. Alternatives combine existing poses with proposed gait/contact work. */
static void review_mouse_patch(building_clock_surface_t* r, int x, int y, int d, int left, int top, int width, int height, building_clock_draw_color_t color) {
    fill_rect(r, x + (d > 0 ? left : -left - width + 1), y + top, width, height, color);
}

/* Same lavender-whiskered face and body size as production, but articulated
 * locally so the proposals are more than a time warp of the reference. */
static void review_mouse_pose(building_clock_surface_t* r, int x, int y, int d, int lift, int head_x, int head_y, int head_facing, building_clock_point_t front_paw, building_clock_point_t back_paw,
                              int tail_lift) {
    const building_clock_draw_color_t fur = {163, 146, 151, 255}, pink = {225, 149, 151, 255};
    fill_rect(r, x - 4, y - 6 - lift, 8, 5, fur);
    fill_rect(r, x - 3, y - 7 - lift, 6, 2, fur);
    const int nx = x + d * head_x + head_facing * 6, ny = y - 4 + head_y;
    review_mouse_patch(r, nx, ny, head_facing, -5, -2, 4, 4, fur);
    review_mouse_patch(r, nx, ny, head_facing, -5, -5, 3, 4, fur);
    review_mouse_patch(r, nx, ny, head_facing, -4, -4, 2, 2, pink);
    review_mouse_patch(r, nx, ny, head_facing, -7, -3, 2, 2, pink);
    review_mouse_patch(r, nx, ny, head_facing, -2, -2, 1, 1, COLOR_BACKGROUND);
    review_mouse_patch(r, nx, ny, head_facing, 0, 0, 2, 1, pink);
    draw_mouse_whiskers(r, nx, ny, head_facing, 10U);
    review_line(r, x - d * 4, y - 2 - lift, x - d * 10, y - 1 - tail_lift, pink);
    review_line(r, x - d * 10, y - 1 - tail_lift, x - d * 13, y - 3 - tail_lift, pink);
    review_line(r, x + d * 2, y - 3 - lift, x + d * front_paw.x, y + front_paw.y, pink);
    review_line(r, x - d * 2, y - 3 - lift, x + d * back_paw.x, y + back_paw.y, pink);
    review_mouse_patch(r, x, y, d, front_paw.x, front_paw.y, 3, 1, pink);
    review_mouse_patch(r, x, y, d, back_paw.x, back_paw.y, 3, 1, pink);
}

static void review_mouse_skid(building_clock_surface_t* r, unsigned variant, int d, unsigned ms) {
    const unsigned brake = ms < 240U ? 0U : ms < 560U ? ms - 240U : 320U;
    const bool reacting = ms >= 240U && ms < 1120U;
    const bool turned = ms >= (variant == 3U ? 1040U : 880U);
    const int facing = turned ? -d : d;
    int x = 106 + d * (ms < 240U ? (int)ms * 6 / 240 : 6 + (int)(brake * (640U - brake)) / 25600);
    if (ms >= 1120U)
        x -= d * (int)(ms - 1120U) * 7 / 480;
    if (!reacting) {
        building_clock_animal_story_t story = {.phase = BUILDING_CLOCK_ANIMALS_EXPLORE};
        story.mouse = (building_clock_animal_t){.visible = true, .position = {(int16_t)x, 150}, .facing = (int8_t)facing, .pose = BUILDING_CLOCK_ANIMAL_RUN, .gait_units = (uint16_t)(ms / 35U)};
        draw_mouse(r, &story);
        return;
    }
    int lift = 0, hx = 0, hy = 0, tail = 0, head_facing = facing;
    building_clock_point_t front = {4, -1}, back = {-4, -1};
    if (variant == 1U) { /* Front paws plant; head/shoulders lean back. */
        hx = -3;
        hy = -1;
        lift = 1;
        front = (building_clock_point_t){7, -1};
        back.x = -6;
    } else if (variant == 2U) { /* Forepaw drags a visible dust trail. */
        hx = 2;
        hy = 1;
        lift = -1;
        front = (building_clock_point_t){8, -1};
        back.x = -6;
    } else if (variant == 3U) { /* Look behind before the feet pivot. */
        head_facing = ms >= 440U ? -d : d;
        hx = ms >= 440U ? -2 : 1;
        front.y = ms >= 700U ? -3 : -1;
    } else if (variant == 4U) { /* Surprise rear-up, paws held in front. */
        lift = 2;
        hy = -4;
        front = (building_clock_point_t){4, -6};
        tail = 2;
    } else if (variant == 5U) { /* Tail swings high as a counterweight. */
        hx = -2;
        front.x = 6;
        tail = review_triangle(ms - 240U, 880U, 8);
    } else if (variant == 6U) { /* Compress low, then pivot on spread feet. */
        lift = -2;
        hy = 2;
        front.x = 6;
        back.x = -7;
        tail = 3;
    } else { /* Two small braking hops, with tucked airborne paws. */
        const unsigned p = (ms - 240U) % 400U;
        const int hop = p < 240U ? (int)(p * (240U - p)) / 3600 : 0;
        lift = hop;
        hy = -hop;
        front.y = back.y = -1 - hop;
        tail = hop;
    }
    review_mouse_pose(r, x, 150, facing, lift, hx, hy, head_facing, front, back, tail);
    if (variant == 2U || variant == 6U) {
        const int spread = (int)(ms - 240U) / 160;
        fill_rect(r, x - d * (7 + spread), 149, 2, 1, COLOR_ROPE);
        fill_rect(r, x - d * (11 + spread), 148, 1, 1, COLOR_ROPE);
    }
}

static void review_mouse_eating(building_clock_surface_t* r, unsigned variant, int d, unsigned ms) {
    const int x = 112, y = 150;
    const bool eating = ms < 1200U;
    const int chew = review_triangle(ms, variant == 4U ? 600U : 320U, 2);
    int hx = 0, hy = 2, lift = 0, head_facing = d;
    building_clock_point_t front = {4, -1}, back = {-4, -1};
    int cheese_x = x + d * 9, cheese_y = y, cheese_size = ms < 400U ? 7 : ms < 800U ? 5 : 3;
    if (variant == 1U) { /* Hold the actual wedge up to the mouth. */
        hy = eating ? 1 - chew : 0;
        cheese_x = x + d * 7;
        cheese_y = y - 2 - chew;
        front = (building_clock_point_t){5, (int16_t)(-4 - chew)};
    } else if (variant == 2U) { /* Alternate nibbling with a wary look behind. */
        const bool look = ms >= 560U && ms < 960U;
        head_facing = look ? -d : d;
        hy = look ? -3 : 2 + chew;
        front.y = look ? -4 : -1;
    } else if (variant == 3U) { /* Nose buried in cheese, bottom rises on bites. */
        hx = 3;
        hy = eating ? 2 + chew : 0;
        lift = eating ? chew : 0;
        front.x = 6;
        back.x = -6;
    } else if (variant == 4U) { /* Two large bites; conspicuous chewing cheeks. */
        hy = eating ? 1 - chew : 0;
        front = (building_clock_point_t){6, -4};
        cheese_size = ms < 600U ? 7 : 4;
        cheese_x = x + d * 8;
        cheese_y = y - 2;
    } else if (variant == 5U) { /* Eat, then wipe muzzle and scratch an ear. */
        hy = eating ? 2 + chew : -1;
        front = eating ? (building_clock_point_t){5, -1} : (building_clock_point_t){(int16_t)(ms < 1800U ? 6 : 1), (int16_t)(ms < 1800U ? -5 : -8 - chew)};
    } else if (variant == 6U) { /* Brace the wedge with a paw and lean into it. */
        hx = 3;
        hy = eating ? 2 - chew : 0;
        front = (building_clock_point_t){8, -2};
        back.x = -6;
        cheese_x = x + d * 10;
    } else { /* Gather crumbs, then lick both paws at the muzzle. */
        hy = eating ? 2 + chew : -1;
        front = eating ? (building_clock_point_t){6, -1} : (building_clock_point_t){5, (int16_t)(-5 - chew)};
    }
    if (!eating && variant != 5U && variant != 7U) {
        hy = 0;
        front = (building_clock_point_t){4, -1};
    }
    if (ms < 240U && (variant == 1U || variant == 4U)) {
        /* Pick the wedge off its platform before holding it up. */
        cheese_x = x + d * 9 + (cheese_x - x - d * 9) * (int)ms / 240;
        cheese_y = y + (cheese_y - y) * (int)ms / 240;
        front.x = (int16_t)(8 + (front.x - 8) * (int)ms / 240);
        front.y = (int16_t)(-1 + (front.y + 1) * (int)ms / 240);
    }
    if (eating) {
        review_mouse_patch(r, cheese_x, cheese_y, d, -3, -3, cheese_size, 3, COLOR_LADDER);
        review_mouse_patch(r, cheese_x, cheese_y, d, -1, -5, cheese_size > 4 ? 4 : 2, 2, COLOR_WORKER_ACTION);
        fill_rect(r, cheese_x, cheese_y - 2, 1, 1, COLOR_ROPE);
    }
    review_mouse_pose(r, x, y, d, lift, hx, hy, head_facing, front, back, 0);
    const building_clock_draw_color_t pink = {225, 149, 151, 255};
    if (variant == 1U || variant == 4U || variant == 7U) {
        review_line(r, x + d, y - 4, x + d * (front.x - 1), y + front.y + 1, pink);
        review_mouse_patch(r, x, y, d, front.x - 1, front.y + 1, 2, 1, pink);
    }
    if (variant == 4U && eating)
        review_mouse_patch(r, x, y, d, 2, -5 - chew, 3, 3, pink);
    if (eating && (variant == 3U || variant == 7U)) {
        const int p = (int)(ms % 400U);
        fill_rect(r, x + d * (8 + p / 150), y - 3 + p / 130, 1, 1, COLOR_LADDER);
        fill_rect(r, x + d * 7, y - 1, 1, 1, COLOR_WORKER_ACTION);
    }
}

static void review_animal_frame(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned index, unsigned variant, unsigned view, unsigned ms) {
    (void)s;
    if ((index == 9U && variant == 3U) || (index == 4U && variant == 5U))
        variant = 0U;
    building_clock_animal_story_t story = {.phase = BUILDING_CLOCK_ANIMALS_EXPLORE, .phase_elapsed_ms = ms};
    const bool cat = index >= 8U && index <= 12U;
    const bool climbing = index == 3U || index == 11U;
    const bool running = index == 2U || index == 10U || index == 12U || index == 14U;
    const int d = view == 0U ? 1 : -1;
    building_clock_animal_t* a = cat ? &story.cat : &story.mouse;
    *a = (building_clock_animal_t){.visible = true,
                                   .position = {112, 150},
                                   .facing = (int8_t)d,
                                   .climb_direction = view == 0U ? -1 : 1,
                                   .pose = running ? BUILDING_CLOCK_ANIMAL_RUN : BUILDING_CLOCK_ANIMAL_WALK,
                                   .pose_elapsed_ms = (uint16_t)ms,
                                   .gait_units = (uint16_t)(ms / (running ? 35U : 70U))};
    if (cat)
        story.phase = index == 8U ? BUILDING_CLOCK_ANIMALS_SEARCH : index == 12U ? BUILDING_CLOCK_ANIMALS_CHASE_CAT : BUILDING_CLOCK_ANIMALS_CHASE_MOUSE;
    if (index == 0U)
        a->pose = ms < 1000U ? BUILDING_CLOCK_ANIMAL_PEEK : BUILDING_CLOCK_ANIMAL_WALK;
    if (index == 1U || index == 8U)
        a->pose = ms % 1200U < 650U ? BUILDING_CLOCK_ANIMAL_WALK : BUILDING_CLOCK_ANIMAL_SNIFF;
    if (climbing) {
        a->pose = BUILDING_CLOCK_ANIMAL_CLIMB;
        a->position.y = (int16_t)(140 + (view == 0U ? 1 : -1) * (8 - (int)ms / 100));
        for (int rung = 90; rung < 153; rung += 7)
            fill_rect(r, 109, rung, 7, 2, COLOR_LADDER);
        fill_rect(r, 108, 88, 1, 67, COLOR_LADDER);
        fill_rect(r, 116, 88, 1, 67, COLOR_LADDER);
    } else {
        fill_rect(r, 77, 151, 81, 3, COLOR_STEEL);
    }
    if (index == 4U) {
        a->pose = BUILDING_CLOCK_ANIMAL_SKID;
        a->pose_elapsed_ms = (uint16_t)(ms % 800U);
        a->position.x = (int16_t)(112 + d * review_triangle(ms, 1600U, 8));
        if (ms > 800U)
            a->facing = (int8_t)-d;
    }
    if (index == 5U) {
        story.phase = BUILDING_CLOCK_ANIMALS_EAT;
        story.cheese_present = ms < 1200U;
        story.cheese_position = (building_clock_point_t){(int16_t)(112 + d * 9), 150};
        a->pose = BUILDING_CLOCK_ANIMAL_EAT;
    }
    if (variant != 0U && (index == 4U || index == 5U)) {
        if (index == 4U)
            review_mouse_skid(r, variant, d, ms);
        else
            review_mouse_eating(r, variant, d, ms);
        return;
    }
    if (index == 6U) {
        story.phase = BUILDING_CLOCK_ANIMALS_TRANSFORM;
        story.mouse_enlarged = ms >= 900U;
        a->pose = BUILDING_CLOCK_ANIMAL_ROAR;
    }
    if (index == 7U) {
        story.mouse_enlarged = true;
        story.phase = BUILDING_CLOCK_ANIMALS_CHASE_CAT;
        a->pose = BUILDING_CLOCK_ANIMAL_ROAR;
    }
    if (index == 9U) {
        story.phase = ms < 1000U ? BUILDING_CLOCK_ANIMALS_ALERT : BUILDING_CLOCK_ANIMALS_CHASE_MOUSE;
        a->pose = ms < 1000U ? BUILDING_CLOCK_ANIMAL_ALERT : BUILDING_CLOCK_ANIMAL_WALK;
    }
    if (index == 12U) {
        story.phase = ms < 500U ? BUILDING_CLOCK_ANIMALS_STARTLED : BUILDING_CLOCK_ANIMALS_CHASE_CAT;
        a->pose = ms < 500U ? BUILDING_CLOCK_ANIMAL_ALERT : BUILDING_CLOCK_ANIMAL_RUN;
    }
    if (index == 13U) {
        /* First view: mouse over cat. Second: frightened cat over big mouse.
         * Both calls use the actual deterministic jump parabola. */
        story.phase = view == 0U ? BUILDING_CLOCK_ANIMALS_CHASE_MOUSE : BUILDING_CLOCK_ANIMALS_CHASE_CAT;
        story.mouse_enlarged = view != 0U;
        story.mouse = (building_clock_animal_t){.position = {112, 150}, .visible = true, .facing = (int8_t)d, .pose = BUILDING_CLOCK_ANIMAL_RUN, .gait_units = (uint16_t)(ms / 35U)};
        story.cat = story.mouse;
        a = view == 0U ? &story.mouse : &story.cat;
        a->jump_duration_ms = variant == 2U ? 800U : variant == 3U ? 760U : 650U;
        const unsigned begin = variant == 5U ? 80U : 160U;
        if (ms > begin && ms < begin + a->jump_duration_ms)
            a->jump_elapsed_ms = (uint16_t)(ms - begin);
        a->position.x = (int16_t)(90 + (int)(ms < 1000U ? ms : 1000U) * 60 / 1000);
        if (variant == 3U)
            a->position.y += building_clock_animal_jump_offset(a).y / 6;
        if (variant == 0U) {
            draw_cat(r, &story);
            draw_mouse(r, &story);
            return;
        }
    }
    if (index == 14U) {
        story.phase = BUILDING_CLOCK_ANIMALS_EXIT;
        story.mouse_enlarged = true;
        story.cat = story.mouse;
        story.cat.visible = true;
        story.mouse.position.x = (int16_t)(86 + d * (int)ms / 30);
        story.cat.position.x = (int16_t)(112 + d * (int)ms / 30);
        story.mouse.pose = story.cat.pose = BUILDING_CLOCK_ANIMAL_EXIT_JUMP;
        if (variant == 2U || variant == 4U || variant == 7U) {
            story.cat.jump_duration_ms = story.mouse.jump_duration_ms = 650U;
            story.cat.jump_elapsed_ms = ms % 1000U < 650U ? (uint16_t)(ms % 1000U) : 0U;
            story.mouse.jump_elapsed_ms = (ms + 150U) % 1000U < 650U ? (uint16_t)((ms + 150U) % 1000U) : 0U;
        }
        if (variant == 0U) {
            draw_cat(r, &story);
            draw_mouse(r, &story);
            return;
        }
        a = &story.cat;
    }
    if (variant == 0U) {
        draw_animals(r, &(building_clock_scene_snapshot_t){.state.animals = story});
        return;
    }
    const unsigned beat = ms / 160U % 4U;
    const int bob = review_triangle(ms, running ? 360U : 640U, variant == 2U || variant == 5U ? 3 : 2);
    if (index == 0U) {
        if (variant == 1U)
            a->position.x -= (int16_t)(d * (ms < 500U ? 4 : 0));
        if (variant == 2U)
            a->pose = ms % 1200U < 600U ? BUILDING_CLOCK_ANIMAL_PEEK : BUILDING_CLOCK_ANIMAL_SNIFF;
        if (variant == 3U)
            a->pose = ms < 1300U ? BUILDING_CLOCK_ANIMAL_SNIFF : BUILDING_CLOCK_ANIMAL_WALK;
        if (variant == 4U)
            a->position.y -= (int16_t)(ms < 800U ? 2 : 0);
        if (variant == 5U)
            a->pose = ms < 900U ? BUILDING_CLOCK_ANIMAL_PEEK : BUILDING_CLOCK_ANIMAL_ALERT;
        if (variant == 6U)
            a->position.x += (int16_t)(d * (int)ms / 500);
        if (variant == 7U)
            a->pose = ms < 350U ? BUILDING_CLOCK_ANIMAL_PEEK : BUILDING_CLOCK_ANIMAL_WALK;
    } else if (index == 1U || index == 8U) {
        if (variant == 1U || variant == 7U)
            a->pose = BUILDING_CLOCK_ANIMAL_SNIFF;
        if (variant == 2U)
            a->pose = ms % 1000U < 500U ? BUILDING_CLOCK_ANIMAL_SNIFF : BUILDING_CLOCK_ANIMAL_WALK;
        if (variant == 3U)
            a->position.y -= (int16_t)bob;
        if (variant == 5U)
            a->gait_units = (uint16_t)(ms / 110U);
        if (variant == 6U && ms % 1400U > 900U)
            a->facing = (int8_t)-d;
        if (variant == 7U)
            a->position.x += (int16_t)(d * (int)(ms / 400U % 2U));
        a->position.x += (int16_t)(d * review_triangle(ms, 2400U, 5));
    } else if (running) {
        if (variant == 1U)
            a->position.y++;
        if (variant == 2U || variant == 7U)
            a->position.y -= (int16_t)bob;
        if (variant == 3U)
            a->gait_units = (uint16_t)(ms / 24U);
        if (variant == 4U)
            a->gait_units = (uint16_t)(ms / 50U);
        if (variant == 5U && ms % 600U < 180U)
            a->pose = BUILDING_CLOCK_ANIMAL_SNIFF;
        if (variant == 6U) {
            a->pose_elapsed_ms = (uint16_t)(ms * 2U);
            a->gait_units = (uint16_t)(ms / 40U + 2U);
        }
        if (index == 12U && variant == 3U)
            a->facing = beat < 2U ? (int8_t)-d : (int8_t)d;
    } else if (climbing) {
        if (variant == 1U)
            a->gait_units = (uint16_t)(ms / 55U);
        if (variant == 2U)
            a->position.x += (int16_t)(beat < 2U ? -1 : 1);
        if (variant == 3U)
            a->gait_units = (uint16_t)(ms / 110U);
        if (variant == 4U)
            a->position.y -= (int16_t)(view == 0U ? 2 : -2);
        if (variant == 5U)
            a->gait_units = (uint16_t)((ms / 300U) * 3U);
        if (variant == 6U)
            a->position.y -= (int16_t)bob;
        if (variant == 7U)
            a->gait_units = (uint16_t)(ms / 140U + 2U);
    } else if (index == 6U) {
        if (variant == 1U)
            a->position.y -= (int16_t)bob;
        if (variant == 3U || variant == 7U)
            a->position.y += (int16_t)(ms < 900U ? 2 : 0);
        if (variant == 4U)
            story.mouse_enlarged = ms >= 700U;
        if (variant == 6U)
            story.phase_elapsed_ms = ms < 900U ? ms * 2U : 1800U;
        if (variant == 5U)
            a->pose_elapsed_ms = (uint16_t)(ms * 3U / 2U);
        if (variant == 7U && ms >= 900U && ms < 1300U)
            a->position.y -= (int16_t)review_triangle(ms - 900U, 400U, 4);
    } else if (index == 7U) {
        if (variant == 2U)
            a->position.y -= (int16_t)(beat % 2U);
        if (variant == 3U)
            a->position.x += (int16_t)(d * 2);
        if (variant == 4U)
            a->pose_elapsed_ms = (uint16_t)(ms * 2U);
        if (variant == 5U)
            a->pose = beat < 2U ? BUILDING_CLOCK_ANIMAL_ALERT : BUILDING_CLOCK_ANIMAL_ROAR;
        if (variant == 6U || variant == 7U)
            a->position.x += (int16_t)(d * review_triangle(ms, 800U, 4));
    } else if (index == 9U) {
        if (variant == 1U)
            a->pose = ms < 300U ? BUILDING_CLOCK_ANIMAL_ALERT : BUILDING_CLOCK_ANIMAL_WALK;
        if (variant == 2U || variant == 6U)
            a->position.y++;
        if (variant == 3U)
            a->pose = ms < 1100U ? BUILDING_CLOCK_ANIMAL_ALERT : BUILDING_CLOCK_ANIMAL_WALK;
        if (variant == 5U)
            story.phase = ms < 900U ? BUILDING_CLOCK_ANIMALS_SEARCH : BUILDING_CLOCK_ANIMALS_CHASE_MOUSE;
        if (variant == 7U)
            a->position.x += (int16_t)(d * review_triangle(ms, 1600U, 6));
        if (variant == 6U)
            a->position.x += (int16_t)(d * 2);
    }
    draw_animals(r, &(building_clock_scene_snapshot_t){.state.animals = story});
    const building_clock_point_t jump = building_clock_animal_jump_offset(a);
    const int x = a->position.x + jump.x, y = a->position.y + jump.y;
    const building_clock_draw_color_t paws = cat ? (building_clock_draw_color_t){231, 224, 199, 255} : (building_clock_draw_color_t){225, 149, 151, 255};
    if (index == 0U)
        fill_rect(r, 106, 151, 14, 2, COLOR_BOOTS);
    if (climbing) {
        /* Explicit proposed gripping paws at real drawn rungs. */
        const int grip_y = 90 + ((y - 96) / 7) * 7;
        fill_rect(r, x + (beat < 2U ? -4 : 4), grip_y, 2, 1, paws);
        if (variant == 2U || variant == 7U)
            fill_rect(r, x - 3, y - 2, 2, 1, paws);
    }
    if ((index == 1U || index == 8U) && (variant == 4U || variant == 3U))
        review_line(r, x + d * 3, y - 4, x + d * 5, y - 7, paws);
    if (index == 6U && variant == 2U) {
        const int ring = 10 + (int)(ms / 100U % 4U);
        fill_rect(r, x - ring, y - 5, 2, 1, COLOR_WORKER_ACTION);
        fill_rect(r, x + ring, y - 5, 2, 1, COLOR_WORKER_ACTION);
    }
    if ((index == 7U || index == 13U) && (variant == 1U || variant == 6U)) {
        review_line(r, x + d * 3, y - 5, x + d * (variant == 6U ? 8 : 6), y - (variant == 6U ? 5 : 8), paws);
        review_line(r, x - d * 2, y - 4, x - d * 4, y - 6, paws);
    }
    if (index == 9U && variant == 4U)
        fill_rect(r, x + d * 9, y - 10, 4, 1, (building_clock_draw_color_t){90, 73, 116, 255});
    if (index == 12U && variant == 6U)
        review_line(r, x - d * 9, y - 6, x - d * 11, y - 15, paws);
    if (index == 13U && variant == 7U)
        review_line(r, x + d * 3, y - 4, x + d * 8, y - 1, paws);
    if (index == 13U && variant == 4U && a->jump_elapsed_ms > a->jump_duration_ms / 2U)
        review_line(r, x + d * 2, y - 3, x + d * 4, y - 6, paws);
}
