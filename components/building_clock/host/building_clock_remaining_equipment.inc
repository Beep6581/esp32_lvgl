/* Equipment alternatives are local drawing fixtures. Loads remain attached
 * to their hook/sling until landing; these are not new machinery behaviors. */
static void review_crane_rig(building_clock_surface_t* r, const building_clock_crane_t* crane, const building_clock_load_t* load, unsigned variant, unsigned ms) {
    const int hx = crane->hook_position.x, hy = crane->hook_position.y;
    const int x = load->position.x, y = load->position.y;
    if (variant == 1U) { /* Prominent rotating pulley, rather than a tiny line. */
        fill_rect(r, hx - 5, hy - 4, 11, 8, COLOR_CRANE_DARK);
        fill_rect(r, hx - 3, hy - 3, 7, 6, COLOR_STEEL);
        const unsigned p = ms / 120U % 4U;
        review_line(r, hx - (p % 2U ? 2 : 0), hy - 2, hx + (p % 2U ? 2 : 0), hy + 2, COLOR_CRANE_DARK);
        review_line(r, hx - 2, hy + (p < 2U ? -1 : 1), hx + 2, hy + (p < 2U ? 1 : -1), COLOR_CRANE_DARK);
        review_line(r, hx - 4, crane->travel_y - 4, hx - 4, hy, COLOR_LADDER);
        review_line(r, hx + 4, crane->travel_y - 4, hx + 4, hy, COLOR_LADDER);
    } else if (variant == 2U) { /* Wide spreader and two vertical load straps. */
        fill_rect(r, hx - 12, hy + 3, 25, 3, COLOR_CRANE);
        review_line(r, hx, hy, hx - 11, hy + 3, COLOR_LADDER);
        review_line(r, hx, hy, hx + 11, hy + 3, COLOR_LADDER);
        review_line(r, hx - 11, hy + 6, x - 9, y + 5, COLOR_ROPE);
        review_line(r, hx + 11, hy + 6, x + 8, y + 5, COLOR_ROPE);
    } else if (variant == 4U) { /* A rigid basket makes the suspended cargo read. */
        fill_rect(r, x - 11, y + 5, 23, 3, COLOR_CRANE);
        fill_rect(r, x - 11, y - 9, 2, 16, COLOR_CRANE);
        fill_rect(r, x + 10, y - 9, 2, 16, COLOR_CRANE);
        fill_rect(r, x - 11, y - 9, 23, 2, COLOR_CRANE);
        for (int bar = -6; bar <= 6; bar += 6)
            fill_rect(r, x + bar, y - 8, 1, 13, COLOR_CRANE_DARK);
        review_line(r, hx, hy + 2, x - 10, y - 9, COLOR_LADDER);
        review_line(r, hx, hy + 2, x + 11, y - 9, COLOR_LADDER);
    } else if (variant == 6U) { /* Loose tag line trails, without moving the kit. */
        const int trail = review_triangle(ms, 1200U, 5);
        review_line(r, x + 8, y + 5, x + 13, y + 10, COLOR_ROPE);
        review_line(r, x + 13, y + 10, x + 16 + trail, y + 14, COLOR_ROPE);
        fill_rect(r, x + 14 + trail, y + 13, 4, 2, COLOR_WORKER_ACTION);
    } else if (variant == 7U) { /* Four corner chains, square lifting frame. */
        fill_rect(r, x - 12, y + 5, 25, 3, COLOR_STEEL);
        fill_rect(r, x - 12, y - 8, 2, 14, COLOR_STEEL);
        fill_rect(r, x + 11, y - 8, 2, 14, COLOR_STEEL);
        review_line(r, hx, hy, x - 11, y - 8, COLOR_LADDER);
        review_line(r, hx, hy, x + 12, y - 8, COLOR_LADDER);
        review_line(r, x - 11, y - 8, x + 11, y + 5, COLOR_ROPE);
        review_line(r, x + 11, y - 8, x - 11, y + 5, COLOR_ROPE);
    }
}

static void review_equipment_frame(building_clock_surface_t* r, building_clock_scene_snapshot_t* s, unsigned index, unsigned variant, unsigned ms) {
    building_clock_world_t* world = (building_clock_world_t*)s->world;
    if (index == 0U) {
        world->platform_count = 2U;
        world->platforms[0] = (building_clock_platform_t){.x_start = 85, .x_end = 127, .surface_y = 150};
        world->platforms[1] = (building_clock_platform_t){.x_start = 163, .x_end = 200, .surface_y = 150};
        world->crane_count = s->state.crane_count = 1U;
        world->cranes[0] = (building_clock_crane_layout_t){.base_position = {76, 151}, .home_hook_position = {108, 93}, .working_area = {76, 78, 124, 75}};
        building_clock_crane_t* c = &s->state.cranes[0];
        /* Hold the exact endpoint briefly so settlement is visible before
         * the review loop restarts. This is not a simulation timing change. */
        const unsigned phase = ms >= 6000U ? 3U : ms / 1500U;
        const unsigned p = ms >= 6000U ? 1000U : ms % 1500U * 1000U / 1500U;
        c->travel_y = 93;
        c->suspended_load_id = phase == 0U ? BUILDING_CLOCK_INVALID_ID : 0U;
        c->hook_position = (building_clock_point_t){(int16_t)(phase < 2U    ? 108
                                                              : phase == 2U ? 108 + (int)p * 72 / 1000
                                                                            : 180),
                                                    (int16_t)(phase == 0U   ? 93 + (int)p * 37 / 1000
                                                              : phase == 1U ? 130 - (int)p * 37 / 1000
                                                              : phase == 2U ? 93
                                                                            : 93 + (int)p * 37 / 1000)};
        c->status = phase == 0U   ? BUILDING_CLOCK_CRANE_LOWERING
                    : phase == 1U ? BUILDING_CLOCK_CRANE_LIFTING
                    : phase == 2U ? BUILDING_CLOCK_CRANE_CARRYING
                                  : BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION;
        c->delivery_position = (building_clock_point_t){180, 130};
        c->pickup_position = (building_clock_point_t){108, 130};
        c->load_attached_ms = 1500U;
        building_clock_load_t* load = &s->state.loads[0];
        load->status = phase == 0U ? BUILDING_CLOCK_LOAD_STAGED : BUILDING_CLOCK_LOAD_SUSPENDED;
        load->machinery_id = 0U;
        load->quantity = 3U;
        load->companion_load_id = variant == 5U ? 1U : BUILDING_CLOCK_INVALID_ID;
        load->position = phase == 0U ? (building_clock_point_t){108, 139} : (building_clock_point_t){c->hook_position.x, (int16_t)(c->hook_position.y + 9)};
        if (variant == 3U && phase >= 1U && phase <= 2U) {
            /* Four-pixel, visibly pendular motion; sling remains attached.
             * Settles before final lowering, never free-flying cargo. */
            static const int swing[] = {0, 2, 3, 4, 4, 4, 3, 2, 0, -2, -3, -4, -4, -4, -3, -2, 0};
            const unsigned t = (ms - 1500U) % 1200U, step = t / 75U;
            const int arc = swing[step] + (swing[step + 1U] - swing[step]) * (int)(t % 75U) / 75;
            const int envelope = phase == 1U ? (p < 250U ? (int)p * 4 : 1000) : 1000 - (int)p;
            const int offset = arc * envelope / 1000;
            load->position.x += (int16_t)offset;
            load->position.y -= (int16_t)(offset * offset / 16);
        }
        draw_platforms(r, world);
        draw_machinery(r, s);
        draw_loads(r, s);
        if (phase > 0U)
            review_crane_rig(r, c, load, variant, ms);
        return;
    }
    if (index >= 1U && index <= 3U) {
        world->cart_route_count = s->state.cart_count = 1U;
        world->cart_routes[0].stop_count = 2U;
        world->cart_routes[0].stops[0].position = (building_clock_point_t){103, 120};
        world->cart_routes[0].stops[1].position = (building_clock_point_t){167, 120};
        world->depot_count = 1U;
        world->depots[0].area = (building_clock_rect_t){160, 120, 25, 30};
        world->debris_bay_count = 1U;
        world->debris_bays[0].area = (building_clock_rect_t){88, 125, 29, 28};
        building_clock_cart_t* cart = &s->state.carts[0];
        cart->current_stop_id = index == 3U ? 1U : 0U;
        cart->target_stop_id = 1U;
        cart->operator_worker_id = 0U;
        cart->rubble_sacks = index == 1U ? 2U : index == 3U ? 1U : 0U;
        cart->pickup_bay_id = index == 2U ? 0U : BUILDING_CLOCK_INVALID_ID;
        cart->route_progress_per_mille = index == 1U ? (uint16_t)(ms * 1000U / 2400U) : 0U;
        cart->transfer_elapsed_ms = index == 1U ? 0U : (uint16_t)(ms % BUILDING_CLOCK_CART_TRANSFER_MS);
        const int x = index == 1U ? 103 + (int)ms * 64 / 2400 : index == 3U ? 167 : 103;
        building_clock_worker_t* w = &s->state.workers[0];
        w->state = index == 1U ? BUILDING_CLOCK_WORKER_PUSH : BUILDING_CLOCK_WORKER_OPERATE_MACHINERY;
        w->platform_activity_phase = index == 1U ? BUILDING_CLOCK_PLATFORM_CART_PUSH : BUILDING_CLOCK_PLATFORM_CART_TRANSFER;
        w->position = (building_clock_point_t){(int16_t)(x - 17), 120};
        s->worker_presentation_positions[0] = w->position;
        draw_machinery(r, s);
        if (variant == 0U || (variant == 1U && (index == 2U || index == 3U))) {
            draw_worker_design(r, s, 0U, false, 0U);
            return;
        }
        const int stroke = review_triangle(ms, 880U, 4);
        review_pose(r, s, 0U, x - 17 + (variant == 2U || variant == 6U ? 1 : 0), 120, 0, index == 1U ? 8 : 6 + stroke / 2,
                    index == 1U ? (variant == 5U                 ? -10
                                   : variant == 7U && ms > 1400U ? -12
                                                                 : -7)
                                : -10 + stroke,
                    variant == 1U || variant == 2U ? 6 : -3, -6, variant == 3U ? 1 : 0);
        if (variant == 4U)
            fill_rect(r, x - 12, 108, 3, 2, COLOR_STEEL);
        if (index == 2U && (variant == 3U || variant == 7U))
            review_line(r, x + 2, 106, x + 3, 132 - (int)cart->transfer_elapsed_ms * 20 / 900, COLOR_ROPE);
        if (index == 3U && (variant == 1U || variant == 5U || variant == 6U)) {
            const int tilt = review_triangle(ms, 900U, 3);
            review_line(r, x - 8, 113, x + 7, 113 - tilt, COLOR_STEEL);
        }
        return;
    }
    if (index == 4U) {
        world->cart_route_count = 0U;
        world->debris_bay_count = 1U;
        world->debris_bays[0].area = (building_clock_rect_t){92, 98, 40, 54};
        s->state.recovery_chutes[0].carrying_sack = true;
        s->state.recovery_chutes[0].elapsed_ms = (uint16_t)(ms % BUILDING_CLOCK_RECOVERY_CHUTE_MS);
        const unsigned age = ms % BUILDING_CLOCK_RECOVERY_CHUTE_MS;
        draw_machinery(r, s);
        if (variant == 0U)
            return;
        const int opening = age < 600U ? 0 : age < 900U ? (int)(age - 600U) * 8 / 300 : 8;
        if (variant == 1U || variant == 7U) {
            fill_rect(r, 108 - opening / 2, 107, 4, 2, COLOR_STEEL);
            fill_rect(r, 112 + opening / 2, 107, 4, 2, COLOR_STEEL);
        }
        if (variant == 7U) {
            review_line(r, 107, 107, 107 - opening / 2, 107 + opening, COLOR_STEEL);
            review_line(r, 116, 107, 116 + opening / 2, 107 + opening, COLOR_STEEL);
        }
        if (variant == 2U)
            fill_rect(r, 108 + opening, 107, 8, 2, COLOR_STEEL);
        if (variant == 3U)
            review_line(r, 108, 107, 116 - opening, 107 + opening, COLOR_STEEL);
        if (variant == 4U)
            review_line(r, 116, 107, 108 + opening, 107 + opening, COLOR_STEEL);
        if (variant == 5U && age > 1000U) {
            fill_rect(r, 108 - (int)(age - 1000U) / 40, 148, 2, 1, COLOR_ROPE);
            fill_rect(r, 115 + (int)(age - 1000U) / 40, 147, 2, 1, COLOR_ROPE);
        }
        if (variant == 6U && age > 1050U)
            fill_rect(r, 108, 148, 8, 2, COLOR_ROPE);
        return;
    }
    if (index == 5U) {
        world->temp_attachment_set_count = 1U;
        building_clock_temp_attachment_set_t* a = &world->temp_attachment_sets[0];
        a->kind = BUILDING_CLOCK_TEMP_STRUCTURE_LADDER;
        a->anchor_count = 2U;
        a->anchors[0] = (building_clock_point_t){112, 90};
        a->anchors[1] = (building_clock_point_t){112, 150};
        s->state.temp_structures[0].status = BUILDING_CLOCK_TEMP_STRUCTURE_ACTIVE;
        s->state.temp_structures[0].attachment_set_id = 0U;
        int progress = review_triangle(ms, 4000U, 1000);
        if (variant == 1U)
            progress = progress / 120 * 120;
        if (variant == 2U)
            progress = progress / 500 * 500;
        if (variant == 4U)
            progress = progress > 900 ? 1000 : progress;
        s->state.temp_structures[0].progress_per_mille = (uint16_t)progress;
        if (variant == 5U || variant == 7U)
            a->kind = BUILDING_CLOCK_TEMP_STRUCTURE_SCAFFOLD;
        fill_rect(r, 85, 152, 55, 3, COLOR_STEEL);
        fill_rect(r, 100, 89, 36, 3, COLOR_STEEL);
        draw_temp_structures(r, s);
        if (variant == 0U)
            return;
        const int top = 150 - progress * 60 / 1000;
        if (variant == 3U || variant == 4U)
            review_line(r, 117, top, 122, 147, COLOR_ROPE);
        if (variant == 5U) {
            for (int level = top + 8; level + 12 < 150; level += 14)
                review_line(r, 105, level, 118, level + 12, COLOR_STEEL_DARK);
        }
        if (variant == 6U && progress < 300)
            fill_rect(r, 89, 145, 17, 3, COLOR_LADDER);
        if (variant == 7U)
            fill_rect(r, 101, top, 23, 3, COLOR_STEEL);
        return;
    }
    if (index == 6U) {
        fill_rect(r, 90, 151, 60, 3, COLOR_STEEL);
        draw_masonry_brick(r, (building_clock_rect_t){105, 145, 9, 6}, COLOR_MASONRY);
        s->state.recent_site_events[0] = (building_clock_site_event_t){.kind = BUILDING_CLOCK_SITE_RUBBLE_LANDED, .position = {112, 148}};
        if (variant == 0U) {
            draw_site_feedback(r, s);
            return;
        }
        if (ms > (variant == 6U ? 400U : 700U))
            return;
        const unsigned count = variant == 1U ? 8U : variant == 3U ? 4U : 5U;
        for (unsigned puff = 0U; puff < count; puff++) {
            const int spread = (int)(puff * 5U % 9U) - 4;
            const int dx = spread * (int)(ms + 150U) / (variant == 2U ? 90 : 160);
            const int dy = variant == 7U ? -(int)ms / 110 + (int)(ms * ms) / 90000 : -(int)ms / (variant == 2U ? 350 : 170);
            const int size = variant == 1U || ms > 400U ? 1 : 2;
            fill_rect(r, 112 + dx, 148 + dy - (int)(puff % 2U), size, size, variant == 5U && ms < 120U ? COLOR_WORKER_ACTION : COLOR_ROPE);
        }
        if (variant == 4U)
            fill_rect(r, 120 + (int)ms / 150, 146 - (int)ms / 200, 1, 1, COLOR_BOOTS);
        return;
    }
    /* Production colon is currently static, so A intentionally does not move. */
    const unsigned beat = ms % 1000U;
    const bool lit = beat < 500U;
    for (unsigned dot = 0U; dot < 2U; dot++) {
        building_clock_draw_color_t color = COLOR_MASONRY;
        int size = 8;
        if (variant == 1U && !lit)
            continue;
        if ((variant == 0U || variant == 2U) && !lit)
            color = COLOR_MASONRY_DARK;
        if (variant == 3U && dot != (ms / 500U % 2U))
            color = COLOR_MASONRY_DARK;
        if (variant == 4U)
            color = beat < 100U ? COLOR_MASONRY_LIGHT : COLOR_MASONRY;
        if (variant == 5U)
            size = 6 + review_triangle(ms, 1000U, 2);
        if (variant == 6U)
            color = beat < 100U || (beat >= 220U && beat < 320U) ? COLOR_MASONRY_LIGHT : COLOR_MASONRY_DARK;
        if (variant == 7U)
            color = beat < 300U ? COLOR_MASONRY_LIGHT : COLOR_MASONRY;
        fill_rect(r, 112 - size / 2, 103 + (int)dot * 24 - size / 2, size, size, color);
    }
}
