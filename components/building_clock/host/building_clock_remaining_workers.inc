/* W12-W16, quiet activities and incident gestures. Proposals reuse the
 * accepted head/torso; changes are limbs, tools and short action staging. */
static void review_pose(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned design, int x, int y, int crouch, int front_x, int front_y, int back_x, int back_y, int foot_lift) {
    const int d = s->state.workers[0].facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
    const building_clock_draw_color_t sleeve = design == 0U ? COLOR_WORKER : COLOR_LADDER;
    const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
    worker_study_body(r, s, design, x, y + crouch);
    draw_limb(r, x - 1, y - 5 + crouch, x - d * 4, y - foot_lift, uniform);
    draw_limb(r, x + 1, y - 5 + crouch, x + d * 4, y, uniform);
    fill_rect(r, x - d * 4 - 1, y - foot_lift, 4, 2, COLOR_BOOTS);
    fill_rect(r, x + d * 4 - 1, y, 4, 2, COLOR_BOOTS);
    hammer_study_arm(r, x, y + crouch, d, -2, x + d * back_x, y + back_y, uniform, sleeve, skin);
    hammer_study_arm(r, x, y + crouch, d, 2, x + d * front_x, y + front_y, uniform, sleeve, skin);
    /* Entry and trolley gestures must not replace the accepted walking gait
     * with planted feet while the fixture travels across the platform. */
    if (foot_lift == 0 && s->state.retaliation.phase == BUILDING_CLOCK_RETALIATION_IDLE &&
        (s->state.workers[0].state == BUILDING_CLOCK_WORKER_WALK || s->state.workers[0].state == BUILDING_CLOCK_WORKER_PUSH)) {
        const building_clock_draw_rect_t clip = r->clip;
        r->clip = (building_clock_draw_rect_t){x - 9, y - 5, 19, 8};
        draw_worker_design(r, s, 0U, false, design);
        r->clip = clip;
    }
}

static void review_clipboard(building_clock_surface_t* r, int x, int y, int d) {
    fill_rect(r, x + d * 5 - 2, y - 11, 6, 8, COLOR_BOOTS);
    fill_rect(r, x + d * 5 - 1, y - 10, 4, 6, COLOR_WORKER);
    fill_rect(r, x + d * 5, y - 8, 2, 1, COLOR_STEEL_DARK);
}

static void review_worker_frame(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned index, unsigned variant, unsigned design, unsigned ms) {
    building_clock_worker_t* w = &s->state.workers[0];
    const int d = w->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    int x = 112, y = 150;
    const int stroke = review_triangle(ms, 880U, 5);
    const unsigned beat = ms / 220U % 4U;
    if (index == 13U) {
        /* Real fall geometry: the preview stops before afterlife/splash. */
        s->state.accident = (building_clock_accident_t){.phase = ms < 450U ? BUILDING_CLOCK_ACCIDENT_STUMBLE : BUILDING_CLOCK_ACCIDENT_FALL,
                                                        .elapsed_ms = ms,
                                                        .fall_ms = 440U,
                                                        .ledge = {110, 93},
                                                        .impact = {(int16_t)(110 + d * 8), 155},
                                                        .direction = (int8_t)d};
        if (ms > 890U)
            return;
        w->presence = BUILDING_CLOCK_WORKER_ACCIDENT;
        w->position = ms < 450U ? s->state.accident.ledge : building_clock_accident_fall_position(&s->state.accident, ms - 450U);
        s->worker_presentation_positions[0] = w->position;
        fill_rect(r, d > 0 ? 80 : 110, 95, 31, 3, COLOR_STEEL);
        fill_rect(r, 100, 155, 40, 3, COLOR_STEEL);
        if (variant == 0U) {
            draw_worker_design(r, s, 0U, false, design);
            return;
        }
        x = w->position.x;
        y = w->position.y;
        /* Fixed upper arms and short forearms swing across the head, not
         * elastic limbs growing out of the torso. Keep A in production. */
        const unsigned period = variant == 4U ? 180U : variant == 3U ? 420U : 320U;
        const int wave = review_triangle(ms, period, variant == 3U ? 8 : 6) - (variant == 3U ? 4 : 3);
        const int other = variant == 2U ? -wave : variant == 5U ? review_triangle(ms + 100U, period, 6) - 3 : wave;
        const int front_y = variant == 7U ? -20 : variant == 6U ? -18 : -17;
        const int back_y = variant == 7U ? -20 : variant == 5U ? -14 : -17;
        const building_clock_worker_presence_t presence = w->presence;
        w->presence = BUILDING_CLOCK_WORKER_PRESENT;
        worker_study_body(r, s, design, x, y);
        w->presence = presence;
        const building_clock_draw_color_t uniform = design == 0U ? (building_clock_draw_color_t){92, 104, 191, 255} : (building_clock_draw_color_t){77, 84, 137, 255};
        const building_clock_draw_color_t skin = design == 0U ? COLOR_SKIN : (building_clock_draw_color_t){213, 153, 120, 255};
        const int kick = beat % 2U == 0U ? 2 : 0;
        draw_limb(r, x - 1, y - 5, x - 4, y - kick, uniform);
        draw_limb(r, x + 1, y - 5, x + 4, y, uniform);
        fill_rect(r, x - 5, y - kick, 4, 2, COLOR_BOOTS);
        fill_rect(r, x + 3, y, 4, 2, COLOR_BOOTS);
        fill_rect(r, x + d, y - 13, 2, 2, COLOR_BACKGROUND);
        for (int side = -1; side <= 1; side += 2) {
            const int swing = side > 0 ? wave : other;
            const int hand_y = (side > 0 ? front_y : back_y) + abs(swing) / 2;
            const int elbow_y = variant == 7U ? y - 16 : y - 13;
            draw_limb(r, x + d * side * 2, y - 10, x + d * side * 4, elbow_y, uniform);
            draw_limb(r, x + d * side * 4, elbow_y, x + d * (side * 4 + swing), y + hand_y, skin);
            fill_rect(r, x + d * (side * 4 + swing), y + hand_y, 2, 2, skin);
        }
        return;
    }
    if (index == 14U) {
        const building_clock_accident_t a = {.seed = 0x13579U, .impact = {112, 150}, .impact_left = 78, .impact_right = 153, .cause = BUILDING_CLOCK_DEATH_FALL};
        fill_rect(r, 78, 151, 75, 3, COLOR_STEEL);
        if (variant == 0U) {
            s->state.accident = a;
            s->state.accident.phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH;
            s->state.accident.elapsed_ms = ms;
            /* Isolate splash from the separately approved angel/demon. */
            if (ms < 900U)
                draw_accident(r, s);
            return;
        }
        for (unsigned particle = 0U; particle < BUILDING_CLOCK_ACCIDENT_PARTICLES; particle++) {
            building_clock_point_t p;
            if (!building_clock_accident_particle(&a, particle, ms, &p))
                continue;
            if (variant == 1U)
                p.x = (int16_t)(112 + (p.x - 112) * 2 / 3);
            if (variant == 2U)
                p.x = (int16_t)(112 + (p.x - 112) * 5 / 4);
            if (variant == 3U && particle % 3U == 0U)
                continue;
            if (variant == 4U && particle % 4U == 0U)
                p.y = (int16_t)(150 + (p.y - 150) * 11 / 10);
            if (variant == 6U)
                p.x = (int16_t)(p.x + (particle % 2U == 0U ? -3 : 3));
            if (variant == 7U)
                p.x = (int16_t)(112 + (p.x - 112) * (int)(ms < 200U ? ms : 200U) / 200);
            const int size = variant == 5U ? 1 : particle % 4U == 0U ? 1 : 2;
            fill_rect(r, p.x, p.y - size, size, size, particle % 3U == 0U ? (building_clock_draw_color_t){255, 73, 63, 255} : (building_clock_draw_color_t){229, 36, 51, 255});
        }
        return;
    }
    fill_rect(r, 77, 152, 81, 3, COLOR_STEEL);
    if (index == 4U) {
        x = 85 + (int)(ms < 1800U ? ms : 1800U) * 24 / 1800;
        w->position.x = (int16_t)x;
        s->worker_presentation_positions[0].x = (int16_t)x;
        w->presence = BUILDING_CLOCK_WORKER_ENTERING;
        w->state = ms < 1800U ? BUILDING_CLOCK_WORKER_WALK : BUILDING_CLOCK_WORKER_IDLE;
        w->platform_activity_phase = BUILDING_CLOCK_PLATFORM_WALK_OUT;
        /* The doorway makes entry, not spontaneous appearance, explicit. */
        fill_rect(r, 76, 125, 10, 27, COLOR_BOOTS);
        outline_rect(r, (building_clock_rect_t){76, 125, 11, 27}, COLOR_STEEL_DARK);
    }
    if (index == 7U && ms >= 800U)
        w->facing = d > 0 ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
    if (index == 0U)
        w->state = BUILDING_CLOCK_WORKER_CLEAR_DEBRIS;
    if (index == 1U) {
        w->state = BUILDING_CLOCK_WORKER_FINISH_JOB;
        w->current_job_id = 0U;
        s->state.jobs[0].kind = BUILDING_CLOCK_JOB_STAGE_MATERIAL;
        s->state.jobs[0].subject.kind = BUILDING_CLOCK_JOB_SUBJECT_LOAD;
        s->state.jobs[0].subject.object_id = 0U;
        s->state.jobs[0].action_duration_ms = 2400U;
        w->carried_load_id = 0U;
        s->state.loads[0].status = BUILDING_CLOCK_LOAD_CARRIED;
        s->state.loads[0].carrier_worker_id = 0U;
        s->state.loads[0].quantity = 2U;
        s->state.loads[0].companion_load_id = BUILDING_CLOCK_INVALID_ID;
        if (variant != 0U && variant != 2U)
            draw_load_bundle(r, (building_clock_point_t){(int16_t)(x + d * 17), 147}, 2U, COLOR_MASONRY);
    }
    if (index == 2U)
        w->state = BUILDING_CLOCK_WORKER_INSPECT;
    if (index == 3U)
        w->state = BUILDING_CLOCK_WORKER_CELEBRATE;
    if (index == 5U)
        w->state = BUILDING_CLOCK_WORKER_REST;
    if (index == 6U)
        w->state = BUILDING_CLOCK_WORKER_WATCH;
    if (index >= 8U && index <= 12U) {
        w->site_activity = index == 8U    ? BUILDING_CLOCK_UPKEEP_SWEEP
                           : index == 9U  ? BUILDING_CLOCK_UPKEEP_TIGHTEN
                           : index == 10U ? BUILDING_CLOCK_UPKEEP_CHECK_TOOLS
                           : index == 11U ? BUILDING_CLOCK_UPKEEP_PLAN
                                          : BUILDING_CLOCK_UPKEEP_SURVEY;
        w->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
        w->site_elapsed_ms = (uint16_t)ms;
        w->state = index == 9U ? BUILDING_CLOCK_WORKER_HAMMER : BUILDING_CLOCK_WORKER_INSPECT;
    }
    if (index == 11U) {
        s->state.worker_count = 2U;
        s->state.workers[1] = *w;
        s->state.workers[1].position.x = (int16_t)(x + d * 25);
        s->worker_presentation_positions[1] = s->state.workers[1].position;
        s->state.workers[1].facing = d > 0 ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
        w->site_partner_id = 1U;
        s->state.workers[1].site_partner_id = 0U;
    }
    if (index == 15U) {
        s->state.worker_count = 2U;
        s->state.retaliation = (building_clock_retaliation_t){
            .phase = ms < 700U ? BUILDING_CLOCK_RETALIATION_ANGRY : BUILDING_CLOCK_RETALIATION_APPROACH, .phase_elapsed_ms = ms < 700U ? ms : ms - 700U, .attacker_id = 0U, .thrower_id = 1U};
        if (ms >= 700U) {
            w->state = BUILDING_CLOCK_WORKER_WALK;
            w->position.x = (int16_t)(x + d * (int)(ms - 700U) / 170);
            s->worker_presentation_positions[0] = w->position;
        }
    }
    if (index == 16U) {
        s->state.animals = (building_clock_animal_story_t){.phase = ms < 600U ? BUILDING_CLOCK_ANIMALS_DROP : BUILDING_CLOCK_ANIMALS_WAIT_MOUSE,
                                                           .phase_elapsed_ms = ms < 600U ? ms : 0U,
                                                           .cheese_present = true,
                                                           .drop_origin = {(int16_t)(x + d * 5), 143},
                                                           .cheese_position = {(int16_t)(x + d * 23), 150}};
    }
    if (index == 17U) {
        w->state = BUILDING_CLOCK_WORKER_OPERATE_MACHINERY;
        w->current_job_id = 0U;
        w->carried_load_id = ms < 1200U ? 0U : BUILDING_CLOCK_INVALID_ID;
        s->state.jobs[0].kind = BUILDING_CLOCK_JOB_OPERATE_CRANE;
        draw_load_bundle(r, (building_clock_point_t){(int16_t)(x + d * 13), 146}, 2U, COLOR_MASONRY);
    }
    if (index == 18U) {
        s->state.worker_count = 2U;
        w->state = BUILDING_CLOCK_WORKER_OPERATE_MACHINERY;
        w->tended_builder_id = 1U;
        s->state.workers[1].rope.moved_vertically = ms < 1320U;
        fill_rect(r, x + 3, y - 7, 9, 6, COLOR_BOOTS);
        fill_rect(r, x + 4, y - 6, 7, 2, COLOR_ROPE);
    }
    if (variant == 0U || variant == remaining_selected_variant(remaining_studies[index].id)) {
        if (index == 1U)
            draw_loads(r, s);
        draw_worker_design(r, s, 0U, false, design);
        if (index == 11U)
            draw_worker_design(r, s, 1U, false, design == 0U ? 3U : 0U);
        if (index == 16U)
            draw_animals(r, s);
        return;
    }
    int fx = 6, fy = -6, bx = -4, by = -6, crouch = 0, lift = 0;
    if (index == 0U) {
        crouch = variant == 6U ? 4 : stroke < 3 ? 2 : 0;
        fx = 5 + stroke;
        fy = -3 - (variant == 1U ? stroke / 2 : stroke);
        bx = 3;
        by = -9;
        if (variant == 3U)
            fy = -4 - review_triangle(ms, 440U, 4);
        if (variant == 4U)
            bx = 7;
        if (variant == 5U)
            fy = -2;
        if (variant == 7U && beat == 0U)
            fx = 7;
        review_line(r, x + d * 3, y - 11, x + d * (fx + 5), y + fy + 5, COLOR_ROPE);
        fill_rect(r, x + d * (fx + 5) - 3, y + fy + 4, 6, 3, COLOR_STEEL);
        for (int p = 0; p < 3; p++)
            draw_masonry_brick(r, (building_clock_rect_t){(int16_t)(x + d * (16 + p * 3)), (int16_t)(148 - p % 2), 4U, 3U}, COLOR_MASONRY);
        if (stroke >= 4)
            fill_rect(r, x + d * 18, y - 6, 2, 2, COLOR_MASONRY_LIGHT);
    } else if (index == 1U || index == 17U) {
        const int p = review_triangle(ms, 2400U, 1000);
        crouch = p < 250 ? (variant == 1U ? 0 : variant == 3U ? 5 : 3) : 0;
        fx = 7 + (1000 - p) * 5 / 1000;
        fy = -2 - p * 7 / 1000;
        bx = variant == 4U ? 2 : fx - 3;
        by = fy + 1;
        if (variant == 5U)
            fx += 2;
        if (variant == 6U)
            bx = 4;
        if (variant == 7U) {
            fx -= 1;
            fy += beat == 0U ? 2 : 0;
        }
        draw_masonry_brick(r, (building_clock_rect_t){(int16_t)(x + d * fx - 3), (int16_t)(y + fy - 3), 7U, 4U}, COLOR_MASONRY_LIGHT);
        if (index == 17U && ms > 1400U) {
            fx = 8;
            fy = -15;
            review_line(r, x + d * 14, y - 20, x + d * 14, y - 6, COLOR_LADDER);
        }
    } else if (index == 2U || index == 12U) {
        bx = 4;
        by = -7;
        fx = beat < 2U ? 8 : variant == 1U || variant == 4U ? 6 : 10;
        fy = beat < 2U ? -8 : variant == 3U || variant == 7U ? -12 : -13;
        if (variant == 5U) {
            review_line(r, x + d * 9, y - 9, x + d * 13, y - 14, COLOR_LADDER);
            fx = 9;
            fy = -9;
        }
        if (variant == 6U) {
            fy = -6 - (int)(beat % 2U);
            fx = 6;
        }
        if (variant == 7U) {
            fx = beat == 3U ? 2 : 8;
            fy = beat == 3U ? -16 : -8;
        }
        review_clipboard(r, x, y, d);
        if (variant == 4U) {
            for (unsigned tick = 0U; tick <= ms / 600U && tick < 3U; tick++)
                fill_rect(r, x + d * 5, y - 9 + (int)tick * 2, 2, 1, COLOR_MASONRY_DARK);
        }
        review_line(r, x + d * fx, y + fy, x + d * (fx + 2), y + fy - 1, COLOR_ROPE);
    } else if (index == 3U) {
        fy = -12 - stroke;
        bx = -5;
        by = -11 - stroke;
        if (variant == 1U) {
            bx = -3;
            by = -5;
        }
        if (variant == 3U) {
            fx = 4;
            fy = -17;
            bx = -4;
            by = -5;
        }
        if (variant == 4U) {
            fx = 2 + stroke / 2;
            bx = -fx;
            fy = by = -9;
        }
        if (variant == 5U) {
            crouch = stroke / 2;
            fy = by = -5;
        }
        if (variant == 6U) {
            fx = 7;
            bx = -7;
            fy = by = -17;
        }
        if (variant == 7U)
            lift = stroke / 2;
    } else if (index == 4U) {
        fy = ms < 1000U ? -15 + stroke / 2 : -6;
        if (variant == 2U) {
            fx = 4;
            fy = -17;
        }
        if (variant == 3U) {
            fx = 5;
            fy = -13;
        }
        if (variant == 4U || variant == 6U) {
            bx = -5;
            by = -11 + (variant == 6U ? stroke / 2 : stroke);
        }
        if (variant == 6U) {
            fx = 3;
            fy = -9;
        }
        if (variant == 5U) {
            draw_toolbox(r, x + d * 7, 149, false);
            fy = -5;
        }
        if (variant == 7U)
            lift = stroke / 2;
    } else if (index == 5U) {
        crouch = 4;
        fy = by = -2;
        bx = -4;
        lift = variant == 1U ? stroke / 2 : 0;
        if (variant == 3U)
            crouch += beat == 0U ? 1 : 0;
        if (variant == 4U) {
            fx = 7;
            bx = -7;
            fy = by = -15 + stroke;
        }
        if (variant == 5U || variant == 6U) {
            fx = 3;
            fy = variant == 6U ? -16 + stroke / 2 : -12;
        }
        if (variant == 7U) {
            fx = -3;
            fy = -6 + stroke / 2;
        }
        fill_rect(r, x - 6, 145, 12, 3, COLOR_STEEL_DARK);
    } else if (index == 6U) {
        fx = variant == 1U ? 4 : variant == 2U ? 5 : variant == 3U ? 2 : 7;
        fy = variant == 1U ? -16 : variant == 2U ? -6 : variant == 3U ? -12 : -10 - stroke;
        if (variant == 5U)
            x += d;
        if (variant == 6U) {
            fx = -1;
            bx = 2;
            fy = -8;
            by = -7;
        }
        if (variant == 7U)
            fy = -8 - stroke;
    } else if (index == 7U) {
        const unsigned turn = variant == 6U ? ms % 800U : ms;
        const bool changed = turn >= (variant == 5U ? 1000U : variant == 7U ? 900U : 800U);
        w->facing = changed ? (d > 0 ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT) : (d > 0 ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT);
        w->passing_side = turn >= 600U && turn < 850U ? 1 : 0;
        draw_worker_design(r, s, 0U, false, design);
        if (variant == 2U)
            fill_rect(r, x - d * 2, y - 13, 1, 1, COLOR_BACKGROUND);
        if (variant == 3U || variant == 7U)
            fill_rect(r, x + d * 3, y - 17, 2, 1, COLOR_LADDER);
        if (variant == 4U)
            fill_rect(r, x + d * 4, y, 3, 1, COLOR_BOOTS);
        return;
    } else if (index == 8U) {
        fx = 5 + (variant == 2U ? stroke / 2 : stroke);
        fy = -5;
        bx = 3;
        by = -10;
        const int brush = x + d * (8 + stroke * (variant == 1U ? 2 : 1));
        review_line(r, x + d * 3, y - 11, brush, y, COLOR_ROPE);
        fill_rect(r, brush - 4, y - 1, 8, 2, COLOR_BOOTS);
        if (variant == 4U) {
            bx = fx - 2;
            by = -9;
        }
        if (variant == 5U)
            fx += 2;
        if (variant == 6U && beat == 3U)
            fy = -8;
        if (variant == 3U) {
            fy = -6;
            bx = 4;
        }
        if (variant == 7U) {
            fx = 4 + stroke;
            bx = 4;
            by = -9;
        }
        if (stroke >= 3)
            fill_rect(r, brush + d * 6, 149 - stroke / 3, 2, 1, COLOR_ROPE);
    } else if (index == 9U) {
        crouch = variant == 4U ? 4 : 2;
        fx = 6 + stroke / 2;
        fy = -1;
        bx = variant == 2U ? fx - 1 : 3;
        by = variant == 2U ? -2 : -5;
        review_line(r, x + d * fx, y - 1, x + d * (fx + (variant == 7U ? 2 : 3)), y + 3 - stroke, COLOR_STEEL);
        fill_rect(r, x + d * 9, y + 2, 2, 2, COLOR_WORKER);
        if (variant == 5U)
            x += d;
        if (variant == 6U && beat < 2U)
            fy = -3;
        if (variant == 3U) {
            fx = 9 - stroke / 2;
            bx = 2;
        }
    } else if (index == 10U) {
        fx = 6 + stroke / 2;
        fy = -5 - stroke;
        bx = 4;
        by = -5;
        draw_toolbox(r, x + d * 10, y, ms > 300U && ms < 2800U);
        review_line(r, x + d * fx, y + fy, x + d * fx, y + fy - 4, COLOR_STEEL);
        if (variant == 1U || variant == 3U || variant == 7U)
            fill_rect(r, x + d * fx - 2, y + fy, 4, 2, COLOR_WORKER);
        if (variant == 4U)
            fx = 5 + (int)(ms / 400U % 3U);
        if (variant == 5U)
            crouch = 2;
        if (variant == 3U) {
            crouch = 1;
            fy = -6 - stroke / 2;
        }
        if (variant == 6U) {
            fx = 6 + (int)(beat % 2U);
            fy = -6;
        }
        if (variant == 7U) {
            fy = ms > 2200U ? -3 : -7 - stroke / 2;
            bx = fx - 2;
            by = fy;
        }
    } else if (index == 11U) {
        const int partner_x = x + d * 25;
        const int transfer = ms < 1500U ? 0 : ms > 2500U ? 1000 : (int)(ms - 1500U);
        const int paper_x = x + d * (10 + transfer * 6 / 1000);
        fx = 9;
        fy = -9 - (variant == 2U || variant == 5U ? stroke / 2 : 0);
        bx = 4;
        by = -6;
        draw_worker_design(r, s, 1U, false, design == 0U ? 3U : 0U);
        fill_rect(r, paper_x - 4, 140, variant == 3U ? 12 : variant == 7U ? 3 : 9, 6, COLOR_WORKER);
        fill_rect(r, paper_x - 2, 142, 4, 1, COLOR_STEEL);
        review_line(r, partner_x - d * 3, 141, paper_x + d * 3, 143, COLOR_SKIN);
        if (variant == 4U)
            fy = -7 - (int)(beat % 2U);
        if (variant == 5U)
            review_line(r, paper_x - 2, 138, paper_x + 2, 141, COLOR_ROPE);
        if (variant == 6U) {
            fx = beat < 2U ? 6 : 10;
            fy = -11;
        }
    } else if (index == 15U) {
        if (ms >= 700U)
            x = w->position.x;
        fx = 5;
        fy = -9 - stroke / 2;
        bx = -5;
        by = -7;
        if (variant == 2U || variant == 7U) {
            fx = 9;
            fy = variant == 7U ? -12 : -11;
        }
        if (variant == 3U)
            fy = by = -6;
        if (variant == 4U) {
            fx = 4;
            fy = -17;
        }
        if (variant == 5U)
            by = -10 - stroke / 2;
        if (variant == 6U)
            lift = stroke / 2;
        fill_rect(r, x + d, y - 14, 2, 1, COLOR_BOOTS);
    } else if (index == 16U) {
        fx = ms < 600U ? 5 + (int)ms / 150 : 5;
        fy = ms < 600U ? -8 + (int)ms / 200 : -6;
        if (variant == 3U)
            fy = -9;
        if (variant == 4U && ms < 250U)
            fx = 1;
        if (variant == 5U)
            fy += 2;
        if (variant == 7U)
            crouch = 3;
        if (variant == 1U)
            fx = 7;
        if (variant == 2U) {
            fx = 6;
            fy = -7;
        }
        if (variant == 6U) {
            fx = 7 + stroke / 2;
            fy = -10 + stroke / 2;
        }
        if (ms < 600U)
            s->state.animals.drop_origin = (building_clock_point_t){(int16_t)(x + d * fx), (int16_t)(y + fy)};
        draw_animals(r, s);
    } else if (index == 18U) {
        const bool turning = s->state.workers[1].rope.moved_vertically;
        const int turn = turning ? review_triangle(ms, variant == 5U ? 660U : 880U, 6) : 3;
        fx = 7 + (turn - 3);
        fy = -5 + (beat < 2U ? -2 : 2);
        bx = variant == 2U || variant == 4U ? fx - 2 : -4;
        by = -7;
        if (variant == 4U)
            by = -12 + turn;
        if (variant == 6U) {
            crouch = 1;
            bx = 2;
            by = -7;
        }
        if (variant == 7U) {
            fx = 5 + review_triangle(ms, 440U, 3);
            fy = -7;
        }
        if (variant == 3U || variant == 6U)
            x += d;
        if (!turning) {
            fx = 5;
            fy = -6;
        }
        if (turning)
            review_line(r, 119, 146, x + d * fx, y + fy, COLOR_LADDER);
    }
    review_pose(r, s, design, x, y, crouch, fx, fy, bx, by, lift);
}
