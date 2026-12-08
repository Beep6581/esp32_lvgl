/* W3-B: hold a live masonry basket in both hands on ordinary worker routes.
 * Ladder grips, rope work, placement and machinery keep their own poses. */
static inline bool two_handed_carry(const building_clock_scene_snapshot_t* scene, uint8_t worker_id) {
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    if (worker->carried_load_id >= BUILDING_CLOCK_MAX_LOADS || worker->presence != BUILDING_CLOCK_WORKER_PRESENT || worker->balance.duration_ms != 0U || worker->rope.phase != BUILDING_CLOCK_ROPE_NONE)
        return false;
    if (worker->state != BUILDING_CLOCK_WORKER_WALK && worker->state != BUILDING_CLOCK_WORKER_CARRY && worker->state != BUILDING_CLOCK_WORKER_WAIT && worker->state != BUILDING_CLOCK_WORKER_IDLE)
        return false;
    const building_clock_load_t* load = &scene->state.loads[worker->carried_load_id];
    return load->status == BUILDING_CLOCK_LOAD_CARRIED && load->carrier_worker_id == worker_id;
}

static inline void draw_two_handed_carry(building_clock_surface_t* renderer, const building_clock_load_t* load, int x, int y, int direction, building_clock_draw_color_t uniform,
                                         building_clock_draw_color_t sleeve, building_clock_draw_color_t skin) {
    const int center = x + direction * 6;
    fill_rect(renderer, center - 5, y - 10, 10, 6, COLOR_BOOTS);
    fill_rect(renderer, center - 5, y - 10, 10, 1, COLOR_ROPE);
    fill_rect(renderer, center - 5, y - 5, 10, 1, COLOR_ROPE);
    for (int rib = -3; rib <= 3; rib += 3)
        fill_rect(renderer, center + rib, y - 9, 1, 4, COLOR_ROPE);
    const uint32_t remaining = ((uint32_t)load->quantity * (1000U - load->placement_progress_per_mille) + 999U) / 1000U;
    for (uint8_t brick = 0U; brick < (remaining > 2U ? 2U : remaining); brick++) {
        draw_masonry_brick(renderer, (building_clock_rect_t){(int16_t)(center - 4 + brick * 5), (int16_t)(y - 12), 5U, 3U}, COLOR_MASONRY_LIGHT);
    }
    draw_limb(renderer, x - direction * 2, y - 9, x, y - 6, uniform);
    draw_limb(renderer, x, y - 6, x + direction * 4, y - 7, sleeve);
    fill_rect(renderer, x + direction * 4, y - 7, 2, 2, skin);
    draw_limb(renderer, x + direction * 2, y - 9, x + direction * 5, y - 7, uniform);
    draw_limb(renderer, x + direction * 5, y - 7, x + direction * 8, y - 7, sleeve);
    fill_rect(renderer, x + direction * 8, y - 7, 2, 2, skin);
}
