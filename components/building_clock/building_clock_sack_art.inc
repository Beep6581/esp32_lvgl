/* W4-E: a carried rubble sack hangs behind the worker on a shoulder sling. */
static inline bool slung_debris(const building_clock_scene_snapshot_t* scene, uint8_t worker_id) {
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    if (worker->carried_debris_id >= BUILDING_CLOCK_MAX_DEBRIS_PIECES || worker->presence != BUILDING_CLOCK_WORKER_PRESENT || worker->balance.duration_ms != 0U ||
        worker->rope.phase != BUILDING_CLOCK_ROPE_NONE)
        return false;
    if (worker->state != BUILDING_CLOCK_WORKER_WALK && worker->state != BUILDING_CLOCK_WORKER_CARRY && worker->state != BUILDING_CLOCK_WORKER_WAIT && worker->state != BUILDING_CLOCK_WORKER_IDLE &&
        worker->state != BUILDING_CLOCK_WORKER_CLIMB)
        return false;
    const building_clock_debris_t* debris = &scene->state.debris[worker->carried_debris_id];
    return debris->status == BUILDING_CLOCK_DEBRIS_CARRIED && debris->reserved_worker_id == worker_id;
}

static inline void draw_sling_sack(building_clock_surface_t* renderer, int x, int y) {
    const building_clock_draw_color_t cloth = {165, 116, 65, 255}, shade = {105, 70, 43, 255};
    fill_rect(renderer, x - 3, y - 5, 7, 6, cloth);
    fill_rect(renderer, x - 4, y - 3, 9, 3, cloth);
    fill_rect(renderer, x - 2, y + 1, 5, 1, shade);
    fill_rect(renderer, x - 1, y - 7, 3, 3, COLOR_ROPE);
    fill_rect(renderer, x - 2, y - 5, 5, 1, COLOR_WORKER);
    fill_rect(renderer, x - 2, y - 3, 1, 3, COLOR_LADDER);
    fill_rect(renderer, x + 2, y - 2, 1, 3, shade);
}

static inline building_clock_point_t sling_drop_position(building_clock_point_t worker, int direction, building_clock_point_t target, unsigned progress) {
    if (progress > 1000U)
        progress = 1000U;
    int x = worker.x - direction * 5, y = worker.y - 4;
    if (progress < 300U) {
        x += direction * 12 * (int)progress / 300;
        y -= 2 * (int)progress / 300;
    } else {
        const int lower = (int)(progress - 300U) * 1000 / 700;
        x = worker.x + direction * 7;
        y -= 2;
        x += (target.x - x) * lower / 1000;
        y += (target.y - y) * lower * lower / 1000000;
    }
    return (building_clock_point_t){(int16_t)x, (int16_t)y};
}
