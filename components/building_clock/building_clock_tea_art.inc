/* Three accepted tea gestures: quiet sip, stir/blow, and too hot.
 * Presentation only: no random draws, particles or persistent animation state. */
static inline unsigned tea_variant(const building_clock_scene_snapshot_t* scene, uint8_t worker_id) {
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    const uint64_t started = scene->state.elapsed_ms >= worker->site_elapsed_ms ? scene->state.elapsed_ms - worker->site_elapsed_ms : 0U;
    /* Work starts on a simulation quantum. The difference also stays constant
     * when scene interpolation advances both clocks between quanta. */
    return (unsigned)((started / BUILDING_CLOCK_SIMULATION_QUANTUM_MS + scene->world->replay.root_seed % 3U + worker_id + worker->incarnation) % 3U);
}

static inline void draw_tea_gesture(building_clock_surface_t* renderer, int x, int y, int direction, uint32_t ms, unsigned variant, building_clock_draw_color_t uniform,
                                    building_clock_draw_color_t sleeve, building_clock_draw_color_t skin) {
    const building_clock_draw_color_t enamel = {219, 224, 206, 255}, steam = {137, 151, 164, 255};
    const bool sipping = ms >= 1600U && ms < 3300U;
    int cup_x = 6, cup_y = -5;
    int elbow_x = 5, elbow_y = -7, hand_x = 6;
    int other_x = -4, other_y = -5;
    if (ms >= 1000U && ms < 1600U)
        cup_y -= (int)(ms - 1000U) * 3 / 600;
    else if (sipping)
        cup_y = -8;
    else if (ms >= 3300U && ms < 3900U)
        cup_y = -8 + (int)(ms - 3300U) * 3 / 600;
    int hand_y = cup_y;
    if (variant == 1U) {
        cup_x = 5;
        other_x = 3;
        other_y = cup_y;
        if (ms < 1100U) {
            hand_x = 6 + (int)(ms / 140U % 3U) - 1;
            hand_y = -10;
            fill_rect(renderer, x + direction * hand_x, y - 9, 1, 4, COLOR_STEEL);
        } else if (ms < 2400U) {
            cup_x = 9;
            cup_y = -7;
            hand_x = 9;
            hand_y = -7;
            other_x = 6;
            other_y = -6;
            if (ms / 180U % 3U != 0U)
                fill_rect(renderer, x + direction * (5 + (int)(ms / 100U % 3U)), y - 11, 1, 1, COLOR_WORKER);
        }
    } else if (variant == 2U && ms >= 2100U && ms < 3300U) {
        cup_x = 9;
        cup_y = -6;
        hand_x = 9;
        hand_y = -6;
        other_x = 3 + (int)(ms / 120U % 3U);
        other_y = -12;
        fill_rect(renderer, x + direction * 4, y - 11, 1, 2, COLOR_BACKGROUND);
        if (ms / 200U % 2U == 0U)
            fill_rect(renderer, x + direction * 6, y - 12, 2, 1, COLOR_WORKER);
    }
    const int other_elbow = other_x < 0 ? -4 : 0;
    draw_limb(renderer, x - direction * 2, y - 9, x + direction * other_elbow, y - 6, uniform);
    draw_limb(renderer, x + direction * other_elbow, y - 6, x + direction * other_x, y + other_y, sleeve);
    fill_rect(renderer, x + direction * other_x, y + other_y, 2, 2, skin);
    draw_limb(renderer, x + direction * 2, y - 9, x + direction * elbow_x, y + elbow_y, uniform);
    draw_limb(renderer, x + direction * elbow_x, y + elbow_y, x + direction * hand_x, y + hand_y, sleeve);
    fill_rect(renderer, x + direction * hand_x, y + hand_y, 2, 2, skin);
    const int cx = x + direction * cup_x, cy = y + cup_y;
    fill_rect(renderer, cx - 2, cy - 4, 4, 4, enamel);
    fill_rect(renderer, cx - 2, cy - 4, 4, 1, COLOR_STEEL);
    fill_rect(renderer, cx + direction * 3, cy - 3, 1, 2, enamel);
    if (variant == 0U && sipping)
        fill_rect(renderer, cx - direction * 3, cy - 4, 1, 2, enamel);
    for (unsigned puff = 0U; puff < (variant == 2U ? 3U : 2U); puff++) {
        const unsigned age = (ms + puff * 230U) % 950U;
        if (age <= 750U) {
            const int drift = (int)((age / 180U + puff) % 3U) - 1;
            fill_rect(renderer, cx + drift + (int)puff % 2, cy - 5 - (int)age / 140, 1, age < 300U ? 2 : 1, steam);
        }
    }
}
