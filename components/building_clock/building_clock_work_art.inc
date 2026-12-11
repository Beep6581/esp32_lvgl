/* Reviewed work gestures sample existing semantic clocks. No retained pose,
 * random draws, new work pauses or renderer-owned simulation state. */
static inline int work_triangle(uint64_t elapsed, unsigned period, int distance) {
    const unsigned phase = (unsigned)(elapsed % period);
    return phase < period / 2U ? (int)phase * distance * 2 / (int)period : (int)(period - phase) * distance * 2 / (int)period;
}

static inline unsigned crane_sling_progress(const building_clock_crane_t* crane, uint64_t elapsed_ms) {
    if (crane->load_attached_ms == 0U)
        return 1000U; /* Existing isolated artwork fixtures have no attachment event. */
    if (elapsed_ms <= crane->load_attached_ms)
        return 0U;
    const uint64_t age = elapsed_ms - crane->load_attached_ms;
    return age >= 300U ? 1000U : (unsigned)(age * 1000U / 300U);
}

static inline bool dangling_rest_pose(const building_clock_scene_snapshot_t* scene, uint8_t worker_id) {
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    const uint64_t started = scene->state.elapsed_ms >= worker->state_elapsed_ms ? scene->state.elapsed_ms - worker->state_elapsed_ms : 0U;
    /* Keep both accepted rest gestures, fixed for the duration of a break.
     * Identity/start time select the artwork without consuming simulation RNG. */
    return worker->state == BUILDING_CLOCK_WORKER_REST && ((worker_id + started / 1000U) & 1U) != 0U;
}

static inline int crane_half_swing(unsigned progress) {
    /* A half sine, sampled with integer interpolation; no retained physics. */
    static const int arc[] = {0, 383, 707, 924, 1000, 924, 707, 383, 0};
    if (progress >= 1000U)
        return 0;
    const unsigned step = progress * 8U / 1000U, fraction = progress * 8U % 1000U;
    return arc[step] + (arc[step + 1U] - arc[step]) * (int)fraction / 1000;
}

static inline int crane_cargo_sway(const building_clock_crane_t* crane) {
    const int distance = abs(crane->delivery_position.x - crane->pickup_position.x);
    if (distance < 4 || crane->abort_requested || crane->returning_cargo)
        return 0;
    const int direction = crane->delivery_position.x > crane->pickup_position.x ? 1 : -1;
    const int amplitude = distance < 24 ? distance / 4 : 6;
    if (crane->status == BUILDING_CLOCK_CRANE_CARRYING) {
        const int travelled = direction * (crane->hook_position.x - crane->pickup_position.x);
        if (travelled <= 0 || travelled >= distance)
            return 0;
        /* Initially the pallet stays behind while the trolley moves away.
         * It catches up smoothly before the trolley stops at its destination. */
        const int lag = travelled < amplitude ? travelled : amplitude;
        return -direction * ((lag * (distance - travelled) + distance - 1) / distance);
    }
    if (crane->status == BUILDING_CLOCK_CRANE_LOWERING_AT_DESTINATION) {
        const int depth = crane->delivery_position.y - crane->travel_y;
        const int lowered = crane->hook_position.y - crane->travel_y;
        if (depth <= 0 || lowered <= 0 || lowered >= depth)
            return 0;
        /* Exactly three diminishing excursions: ahead, behind, ahead.
         * Zero at both phase boundaries and at the real landing position. */
        const unsigned progress = (unsigned)(lowered * 3000 / depth);
        const unsigned swing = progress / 1000U;
        const int height = (amplitude * (3 - (int)swing) + 2) / 3;
        const int offset = (crane_half_swing(progress % 1000U) * height + 500) / 1000;
        return direction * (swing == 1U ? -offset : offset);
    }
    return 0; /* In particular: no sway during the initial vertical lift. */
}

static inline building_clock_point_t crane_draw_hook(const building_clock_crane_t* crane) {
    building_clock_point_t hook = crane->hook_position;
    const int drop = hook.y - (crane->travel_y - 4);
    if (drop > 0) {
        /* Share the lean between the hoist cable and the short pallet sling.
         * At the top most of it is in the sling; while lowering the hook also
         * leans, so the load never appears disconnected from its equipment. */
        hook.x = (int16_t)(hook.x + crane_cargo_sway(crane) * drop / (drop + 14));
    }
    return hook;
}

static inline unsigned work_action_progress(const building_clock_worker_t* worker, const building_clock_job_t* job) {
    const uint32_t duration = job->action_duration_ms != 0U ? job->action_duration_ms : 1U;
    return worker->state_elapsed_ms >= duration ? 1000U : (unsigned)((uint64_t)worker->state_elapsed_ms * 1000U / duration);
}

static inline bool staging_work_pose(const building_clock_scene_snapshot_t* scene, uint8_t worker_id) {
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    if (worker->state != BUILDING_CLOCK_WORKER_FINISH_JOB || worker->current_job_id >= BUILDING_CLOCK_MAX_JOBS || worker->rope.phase != BUILDING_CLOCK_ROPE_NONE)
        return false;
    const building_clock_job_t* job = &scene->state.jobs[worker->current_job_id];
    return job->kind == BUILDING_CLOCK_JOB_STAGE_MATERIAL && job->subject.kind == BUILDING_CLOCK_JOB_SUBJECT_LOAD && job->subject.object_id < BUILDING_CLOCK_MAX_LOADS;
}

static inline building_clock_point_t staging_load_position(const building_clock_scene_snapshot_t* scene, uint8_t worker_id, uint8_t load_id) {
    const building_clock_worker_t* worker = &scene->state.workers[worker_id];
    const building_clock_job_t* job = &scene->state.jobs[worker->current_job_id];
    const unsigned progress = work_action_progress(worker, job);
    const int d = worker->facing == BUILDING_CLOCK_FACING_RIGHT ? 1 : -1;
    const int end_x = load_id == job->subject.object_id ? -3 : 4;
    const building_clock_point_t p = scene->worker_presentation_positions[worker_id];
    /* Finish at the exact bundle position used by apply_job_completion().
     * A short bend between carrying and staging makes the transfer visible. */
    return (building_clock_point_t){(int16_t)(p.x + d * 6 + (end_x - d * 6) * (int)progress / 1000),
                                    (int16_t)(p.y - 9 + (int)progress * 2 / 1000 + (int)(progress < 500U ? progress : 1000U - progress) * 3 / 500)};
}

static inline void draw_work_arm(building_clock_surface_t* renderer, int x, int y, int direction, int shoulder, int hand_x, int hand_y, building_clock_draw_color_t uniform,
                                 building_clock_draw_color_t sleeve, building_clock_draw_color_t skin) {
    const int elbow_x = (x + direction * shoulder + hand_x) / 2 + (shoulder > 0 ? direction : -direction);
    const int elbow_y = (y - 9 + hand_y) / 2 + 2;
    draw_limb(renderer, x + direction * shoulder, y - 9, elbow_x, elbow_y, uniform);
    draw_limb(renderer, elbow_x, elbow_y, hand_x, hand_y, sleeve);
    fill_rect(renderer, hand_x, hand_y, 2, 2, skin);
}

typedef struct {
    int hand_x, hand_y, handle_x;
    bool impact;
} hammer_gesture_t;

static inline hammer_gesture_t hammer_gesture(int x, int y, int direction, int target_x, int target_y, uint64_t elapsed) {
    /* W11 B, three-row sheet: unchanged lift/strike, one-pixel rebound. */
    const unsigned ms = (unsigned)(elapsed % 880U);
    const int contact_x = (target_x - x) * direction - 2, contact_y = target_y - y + 4;
    int hx, hy, handle;
    if (ms < 400U) {
        const int p = (int)ms * 1000 / 400;
        hx = 5 - p / 1000;
        hy = -10 - 5 * p / 1000;
        handle = 2 - 5 * p / 1000;
    } else if (ms < 520U) {
        const int p = ((int)ms - 400) * 1000 / 120, swing = p * (p + 1000) / 2000;
        hx = 4 + (contact_x - 4) * swing / 1000;
        hy = -15 + (contact_y + 15) * swing / 1000;
        handle = -3 + 5 * swing / 1000;
    } else if (ms < 630U) {
        hx = contact_x;
        handle = 2;
        unsigned recoil = 0U;
        if (ms >= 530U && ms < 560U)
            recoil = (ms - 530U) * 1000U / 30U;
        else if (ms >= 560U) {
            const unsigned p = (ms - 560U) * 1000U / 70U;
            recoil = 1000U - p * p / 1000U;
        }
        hy = contact_y - (int)((recoil + 500U) / 1000U);
    } else {
        const int p = ((int)ms - 630) * 1000 / 250;
        hx = contact_x + (5 - contact_x) * p / 1000;
        hy = contact_y + (-10 - contact_y) * p / 1000;
        handle = 2;
    }
    return (hammer_gesture_t){x + direction * hx, y + hy, direction * handle, ms >= 520U && ms < 550U};
}

static inline void draw_plumb_line(building_clock_surface_t* renderer, int x, int y, int direction, uint32_t ms) {
    /* Q15 C. Outboard of the girder front, like the crane's lifting plane. */
    const unsigned extension = ms < 800U ? ms * 1000U / 800U : ms < 4000U ? 1000U : ms < 4800U ? (4800U - ms) * 1000U / 800U : 0U;
    const int hand_x = x + direction * 7, hand_y = y - 16;
    const int swing = ms < 2400U ? (work_triangle(ms, 800U, 4) - 2) * (2400 - (int)ms) / 2400 : 0;
    const int bob_x = hand_x + swing, bob_y = hand_y + 4 + (int)extension * 30 / 1000;
    set_color(renderer, COLOR_ROPE);
    (void)building_clock_draw_line(renderer, hand_x, hand_y, bob_x, bob_y);
    fill_rect(renderer, bob_x - 1, bob_y, 3, 3, COLOR_STEEL);
    fill_rect(renderer, bob_x, bob_y + 3, 1, 1, COLOR_WORKER);
    fill_rect(renderer, hand_x - 2, hand_y - 1, 4, 2, COLOR_BOOTS);
}

static inline building_clock_point_t draw_inspection_clipboard(building_clock_surface_t* renderer, int x, int y, int direction, uint32_t elapsed) {
    const int board_x = x + direction * 5;
    fill_rect(renderer, board_x - 2, y - 11, 6, 8, COLOR_BOOTS);
    fill_rect(renderer, board_x - 1, y - 10, 4, 6, COLOR_WORKER);
    const int tip_x = board_x - 1 + work_triangle(elapsed, 560U, 3);
    const int tip_y = y - 9 + (int)(elapsed / 560U % 3U);
    /* The tip slides over paper; the visible shaft reaches back to the hand.
     * Dense integer sampling keeps the stroke smooth at native resolution. */
    set_color(renderer, COLOR_ROPE);
    (void)building_clock_draw_line(renderer, tip_x, tip_y, tip_x + direction * 3, tip_y - 3);
    fill_rect(renderer, tip_x, tip_y, 1, 1, COLOR_MASONRY_DARK);
    return (building_clock_point_t){(int16_t)(tip_x + direction * 3), (int16_t)(tip_y - 3)};
}

#include "building_clock_binocular_art.inc"
