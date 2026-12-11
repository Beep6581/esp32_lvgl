#include "building_clock_upkeep.h"
#include "building_clock_accidents.h"
#include "building_clock_events.h"
#include "building_clock_geometry.h"

#include <stddef.h>
#include <stdlib.h>

#define WORK_SPACING 23
#define PICKUP_MS building_clock_event_defaults.pickup_ms
#define WORK_MS building_clock_event_defaults.work_ms
#define MEETING_MS building_clock_event_defaults.meeting_ms
#define MEETING_PATIENCE_MS 4000U
static bool on_platform(const building_clock_platform_t* platform, building_clock_point_t point);

const building_clock_event_tuning_t building_clock_event_defaults = {
    .interval_ms = {[BUILDING_CLOCK_EVENT_BOTTLE] = 7500U,
                    [BUILDING_CLOCK_EVENT_SMOKE] = 7500U,
                    [BUILDING_CLOCK_EVENT_REST] = 7500U,
                    [BUILDING_CLOCK_EVENT_TEA] = 7500U,
                    [BUILDING_CLOCK_EVENT_SWEEP] = 15000U,
                    [BUILDING_CLOCK_EVENT_TIGHTEN] = 15000U,
                    [BUILDING_CLOCK_EVENT_TOOLS] = 15000U,
                    [BUILDING_CLOCK_EVENT_PLAN] = 22500U,
                    [BUILDING_CLOCK_EVENT_TURN] = 3500U},
    .fatal_interval_ms = 50000U,
    .animal_interval_ms = 240000U,
    .jitter_per_mille = 250U,
    .work_ms = 3400U,
    .meeting_ms = 4200U,
    .pickup_ms = 650U,
    .incidents = {.balance_interval_ms = 22500U,
                  .recovery_min_ms = 2000U,
                  .recovery_max_ms = 3000U,
                  .edge_distance = 10U,
                  .edge_fall_per_mille = 120U,
                  .bottle_edge_fall_per_mille = 650U,
                  .bottle_collisions = true,
                  .retaliation_per_mille = 500U},
};

uint32_t building_clock_event_delay(building_clock_random_t* random, uint32_t mean_ms) {
    const uint32_t variation = (uint32_t)((uint64_t)mean_ms * building_clock_event_defaults.jitter_per_mille / 1000U);
    return building_clock_random_range(random, mean_ms - variation, mean_ms + variation + 1U);
}

bool building_clock_incident_path_safe(const building_clock_simulation_t* s, const building_clock_world_t* world, uint8_t id, building_clock_point_t from, building_clock_point_t to) {
    if (id >= s->state.worker_count || s->state.workers[id].route_purpose == BUILDING_CLOCK_WORKER_ROUTE_EVACUATION ||
        (s->state.preparation.active && (s->state.preparation.positioned_worker_mask & (uint16_t)(1U << id)) != 0U))
        return false;
    const int left = from.x < to.x ? from.x : to.x, right = from.x > to.x ? from.x : to.x;
    const int top = from.y < to.y ? from.y : to.y, bottom = from.y > to.y ? from.y : to.y;
    for (unsigned index = 0U; index < (unsigned)s->state.hazard_count + BUILDING_CLOCK_DIGIT_COUNT; index++) {
        building_clock_rect_t r;
        if (index < s->state.hazard_count)
            r = s->state.hazards[index].area;
        else {
            const unsigned digit = index - s->state.hazard_count;
            if (!s->state.preparation.active || (s->state.preparation.prepared_mask & (1U << digit)) == 0U)
                continue;
            r = world->digit_work_areas[digit].hazard_area;
        }
        if (left <= r.x + r.width + 6 && right >= r.x - 6 && top <= r.y + r.height && bottom >= r.y - 6)
            return false;
    }
    return true;
}

bool building_clock_incidental_path_safe(const building_clock_simulation_t* s, const building_clock_world_t* world, uint8_t id, building_clock_point_t from, building_clock_point_t to) {
    if (!building_clock_incident_path_safe(s, world, id, from, to))
        return false;
    const int left = from.x < to.x ? from.x : to.x, right = from.x > to.x ? from.x : to.x;
    /* Roofs and service positions directly above/below a rebuilding digit are
     * part of that work front, even after its collapse hazard has cleared.
     * Breaks remain possible elsewhere rather than intoxicating the waiting
     * construction crew just before the next dependent section becomes ready. */
    for (unsigned digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_digit_state_t* project = &s->state.digits[digit];
        const building_clock_rect_t area = world->digit_work_areas[digit].work_halo;
        if (project->lifecycle != BUILDING_CLOCK_DIGIT_STABLE && left <= area.x + area.width && right >= area.x)
            return false;
    }
    return true;
}

void building_clock_incidental_finish(building_clock_simulation_t* s, uint8_t id, bool completed) {
    building_clock_worker_t* w = &s->state.workers[id];
    if (w->incidental_kind == 0U)
        return;
    const unsigned kind = w->incidental_kind - 1U;
    if (completed)
        s->incidental_completed[kind]++;
    else
        s->incidental_cancelled[kind]++;
    w->incidental_kind = 0U;
    w->incidental_elapsed_ms = 0U;
}

bool building_clock_ambient_advance(building_clock_simulation_t* s, const building_clock_world_t* world, uint8_t id, uint32_t delta) {
    building_clock_worker_t* w = &s->state.workers[id];
    if (building_clock_retaliation_claims_worker(s, id))
        return false;
    const bool safe = building_clock_incidental_path_safe(s, world, id, w->position, w->position);
    if (w->incidental_kind != 0U && w->site_activity == BUILDING_CLOCK_UPKEEP_NONE && (!safe || w->current_job_id != BUILDING_CLOCK_INVALID_ID || w->route_purpose != BUILDING_CLOCK_WORKER_ROUTE_NONE))
        building_clock_incidental_finish(s, id, false);
    if (!safe || w->current_job_id != BUILDING_CLOCK_INVALID_ID || w->route_purpose != BUILDING_CLOCK_WORKER_ROUTE_NONE || w->site_activity != BUILDING_CLOCK_UPKEEP_NONE)
        return false;
    if (w->incidental_kind == 0U) {
        bool platform = false;
        for (unsigned p = 0U; p < world->platform_count; p++)
            platform |= on_platform(&world->platforms[p], w->position);
        if (!platform)
            return false;
        unsigned kind = BUILDING_CLOCK_EVENT_COUNT;
        for (unsigned candidate = BUILDING_CLOCK_EVENT_BOTTLE; candidate <= BUILDING_CLOCK_EVENT_REST; candidate++) {
            if (s->incidental_due_ms[candidate] <= s->state.elapsed_ms && (kind == BUILDING_CLOCK_EVENT_COUNT || s->incidental_due_ms[candidate] < s->incidental_due_ms[kind]))
                kind = candidate;
        }
        if (kind != BUILDING_CLOCK_EVENT_COUNT) {
            w->incidental_kind = (uint8_t)(kind + 1U);
            w->incidental_elapsed_ms = 0U;
            w->behavior_timer_ms = 4000U;
            w->throw_forward = building_clock_random_bounded(&s->worker_random, 2U) != 0U;
            s->incidental_started[kind]++;
            s->incidental_due_ms[kind] = s->state.elapsed_ms + building_clock_event_delay(&s->worker_random, building_clock_event_defaults.interval_ms[kind]);
        }
    }
    const uint8_t observed = w->incidental_kind == 0U ? building_clock_observation_digit(world, &s->state, w->position) : BUILDING_CLOCK_INVALID_ID;
    if (s->state.elapsed_ms >= s->incidental_due_ms[BUILDING_CLOCK_EVENT_TURN] &&
        (w->incidental_kind == 0U || w->incidental_kind != BUILDING_CLOCK_EVENT_BOTTLE + 1U || w->incidental_elapsed_ms >= 2300U)) {
        w->facing = w->facing == BUILDING_CLOCK_FACING_LEFT ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
        s->incidental_started[BUILDING_CLOCK_EVENT_TURN]++;
        s->incidental_completed[BUILDING_CLOCK_EVENT_TURN]++;
        s->incidental_due_ms[BUILDING_CLOCK_EVENT_TURN] = s->state.elapsed_ms + building_clock_event_delay(&s->worker_random, building_clock_event_defaults.interval_ms[BUILDING_CLOCK_EVENT_TURN]);
    }
    if (w->incidental_kind == 0U) {
        if (w->state != BUILDING_CLOCK_WORKER_WATCH || w->observed_digit_id != observed)
            w->state_elapsed_ms = 0U;
        else
            w->state_elapsed_ms += delta;
        w->observed_digit_id = observed;
        w->state = BUILDING_CLOCK_WORKER_WATCH;
        if (observed < BUILDING_CLOCK_DIGIT_COUNT) {
            const building_clock_point_t target = building_clock_rect_center(world->digit_work_areas[observed].envelope);
            w->facing = target.x < w->position.x ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
        }
        return true;
    }
    w->observed_digit_id = BUILDING_CLOCK_INVALID_ID;
    static const building_clock_worker_state_kind_t poses[] = {BUILDING_CLOCK_WORKER_DRINK, BUILDING_CLOCK_WORKER_SMOKE, BUILDING_CLOCK_WORKER_REST};
    w->state = poses[w->incidental_kind - 1U];
    w->incidental_elapsed_ms = (uint16_t)(w->incidental_elapsed_ms + delta);
    w->behavior_timer_ms = 4000U + w->incidental_elapsed_ms;
    if (w->incidental_elapsed_ms >= 4000U) {
        building_clock_incidental_finish(s, id, true);
        w->state = BUILDING_CLOCK_WORKER_IDLE;
        w->behavior_timer_ms = 0U;
    }
    return true;
}

static bool on_platform(const building_clock_platform_t* platform, building_clock_point_t point) {
    return point.y == platform->surface_y && point.x >= platform->x_start && point.x <= platform->x_end;
}

static bool clear_ladders(const building_clock_world_t* world, building_clock_point_t point) {
    for (uint8_t id = 0U; id < world->ladder_count; id++) {
        const building_clock_ladder_t* ladder = &world->ladders[id];
        if ((point.y == ladder->top_y || point.y == ladder->bottom_y) && abs(point.x - ladder->x) < 14) {
            return false;
        }
    }
    return true;
}

static bool available(const building_clock_worker_t* worker) {
    if (worker->balance.duration_ms != 0U || worker->incidental_kind != 0U)
        return false;
    return worker->presence == BUILDING_CLOCK_WORKER_PRESENT && worker->current_job_id == BUILDING_CLOCK_INVALID_ID && worker->route_purpose == BUILDING_CLOCK_WORKER_ROUTE_NONE &&
           worker->rope.phase == BUILDING_CLOCK_ROPE_NONE && worker->carried_load_id == BUILDING_CLOCK_INVALID_ID && worker->carried_debris_id == BUILDING_CLOCK_INVALID_ID &&
           worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE && (worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_NONE || worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_REST);
}

static bool clear_position(const building_clock_simulation_t* simulation, building_clock_point_t point, uint8_t self, uint8_t partner) {
    for (uint8_t id = 0U; id < simulation->state.worker_count; id++) {
        if (id == self || id == partner || simulation->state.workers[id].presence != BUILDING_CLOCK_WORKER_PRESENT) {
            continue;
        }
        const building_clock_worker_t* other = &simulation->state.workers[id];
        const building_clock_point_t target = other->site_activity != BUILDING_CLOCK_UPKEEP_NONE ? other->platform_activity_position : other->position;
        if (target.y == point.y && abs(target.x - point.x) < WORK_SPACING) {
            return false;
        }
    }
    return true;
}

void building_clock_upkeep_init(building_clock_simulation_t* simulation, const building_clock_world_t* world) {
    for (unsigned kind = 0U; kind < BUILDING_CLOCK_EVENT_COUNT; kind++)
        simulation->incidental_due_ms[kind] = building_clock_event_defaults.interval_ms[kind] == 0U
                                                  ? UINT64_MAX
                                                  : simulation->state.elapsed_ms + building_clock_event_delay(&simulation->worker_random, building_clock_event_defaults.interval_ms[kind]);
    for (uint8_t id = 0U; id < world->platform_count; id++) {
        const building_clock_platform_t* platform = &world->platforms[id];
        building_clock_upkeep_station_t* station = &simulation->state.upkeep[id];
        station->owner_worker_id = BUILDING_CLOCK_INVALID_ID;
        if (platform->x_end - platform->x_start < 82) {
            continue;
        }
        /* Keep the bench away from ladder mouths and leave room either side
         * for a colleague. This does not add geometry or navigation nodes. */
        for (int16_t x = (int16_t)(platform->x_start + 26); x <= platform->x_end - 26; x = (int16_t)(x + 9)) {
            const building_clock_point_t point = {x, platform->surface_y};
            if (clear_ladders(world, point) && clear_ladders(world, (building_clock_point_t){(int16_t)(x + 24), point.y})) {
                station->home = point;
                station->tool_position = point;
                station->enabled = true;
                station->dust_mask = (uint8_t)(1U << (id % 3U));
                station->loose_joint = 1U;
                station->wear_elapsed_ms = (uint16_t)(id * 1201U);
                break;
            }
        }
    }
}

void building_clock_upkeep_tick(building_clock_simulation_t* simulation, uint32_t elapsed_ms) {
    if (!simulation->state.clock_initialized) {
        return;
    }
    for (uint8_t id = 0U; id < BUILDING_CLOCK_MAX_PLATFORM_SPANS; id++) {
        building_clock_upkeep_station_t* station = &simulation->state.upkeep[id];
        if (!station->enabled) {
            continue;
        }
        station->wear_elapsed_ms = (uint16_t)(station->wear_elapsed_ms + elapsed_ms);
        if (station->wear_elapsed_ms >= 30000U) {
            station->wear_elapsed_ms = 0U;
            station->dust_mask |= (uint8_t)(1U << (station->rounds_completed % 3U));
            station->loose_joint = 1U;
        }
    }
}

static void start_worker(building_clock_worker_t* worker, uint8_t station, uint8_t kind, uint8_t partner, building_clock_point_t target, bool fetch) {
    worker->site_activity = kind;
    worker->site_phase = fetch ? BUILDING_CLOCK_UPKEEP_FETCH : BUILDING_CLOCK_UPKEEP_APPROACH;
    worker->site_station_id = station;
    worker->site_partner_id = partner;
    worker->site_elapsed_ms = 0U;
    worker->platform_activity_phase = BUILDING_CLOCK_PLATFORM_UPKEEP;
    worker->platform_activity_position = target;
    worker->platform_motion_remainder_ms = 0U;
    worker->state = BUILDING_CLOCK_WORKER_WALK;
}

bool building_clock_upkeep_start(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id) {
    building_clock_worker_t* worker = &simulation->state.workers[worker_id];
    if (!simulation->state.clock_initialized || !available(worker) || worker->behavior_timer_ms < 1000U || building_clock_retaliation_claims_worker(simulation, worker_id) ||
        !building_clock_incidental_path_safe(simulation, world, worker_id, worker->position, worker->position) || worker->current_node_id >= world->navigation.node_count ||
        building_clock_navigation_node_capacity(world, worker->current_node_id) < BUILDING_CLOCK_MAX_WORKERS) {
        return false;
    }
    /* Oldest due event first: a constant tea-first ordering starves paired
     * drawing reviews whenever one shared bench is in demand. */
    uint16_t considered = 0U;
    for (unsigned attempt = BUILDING_CLOCK_EVENT_TEA; attempt <= BUILDING_CLOCK_EVENT_PLAN; attempt++) {
        unsigned event = BUILDING_CLOCK_EVENT_COUNT;
        uint64_t earliest = simulation->state.elapsed_ms + 1U;
        for (unsigned kind = BUILDING_CLOCK_EVENT_TEA; kind <= BUILDING_CLOCK_EVENT_PLAN; kind++) {
            if ((considered & (1U << kind)) == 0U && simulation->incidental_due_ms[kind] < earliest) {
                earliest = simulation->incidental_due_ms[kind];
                event = kind;
            }
        }
        if (event == BUILDING_CLOCK_EVENT_COUNT)
            break;
        considered |= (uint16_t)(1U << event);
        for (uint8_t id = 0U; id < world->platform_count; id++) {
            building_clock_upkeep_station_t* station = &simulation->state.upkeep[id];
            const building_clock_platform_t* platform = &world->platforms[id];
            if (!station->enabled || !on_platform(platform, worker->position)) {
                continue;
            }
            static const uint8_t kinds[] = {BUILDING_CLOCK_UPKEEP_TEA, BUILDING_CLOCK_UPKEEP_SWEEP, BUILDING_CLOCK_UPKEEP_TIGHTEN, BUILDING_CLOCK_UPKEEP_CHECK_TOOLS, BUILDING_CLOCK_UPKEEP_PLAN};
            uint8_t kind = kinds[event - BUILDING_CLOCK_EVENT_TEA];
            if (station->owner_worker_id != BUILDING_CLOCK_INVALID_ID)
                continue;
            uint8_t partner = BUILDING_CLOCK_INVALID_ID;
            building_clock_point_t work = station->home;
            if (kind == BUILDING_CLOCK_UPKEEP_PLAN)
                work.x = worker->position.x; /* Drawings can be unrolled locally. */
            if (kind == BUILDING_CLOCK_UPKEEP_SWEEP) {
                bool found_patch = false;
                for (unsigned patch = 0U; patch < 3U; patch++) {
                    if (station->dust_mask != 0U && (station->dust_mask & (1U << patch)) == 0U)
                        continue;
                    const building_clock_point_t point = {(int16_t)(platform->x_end - 34 - (int)patch * 13), platform->surface_y};
                    if (clear_ladders(world, point) && clear_position(simulation, point, worker_id, BUILDING_CLOCK_INVALID_ID)) {
                        work = point;
                        found_patch = true;
                        break;
                    }
                }
                if (!found_patch) {
                    continue;
                }
            }
            if (kind == BUILDING_CLOCK_UPKEEP_PLAN || kind == BUILDING_CLOCK_UPKEEP_TEA) {
                for (uint8_t other = 0U; other < simulation->state.worker_count; other++) {
                    const building_clock_worker_t* colleague = &simulation->state.workers[other];
                    if (other != worker_id && !building_clock_retaliation_claims_worker(simulation, other) && available(colleague) && on_platform(platform, colleague->position) &&
                        abs(colleague->position.x - work.x) <= 100 && building_clock_incidental_path_safe(simulation, world, other, colleague->position, work) &&
                        building_clock_navigation_node_capacity(world, colleague->current_node_id) >= BUILDING_CLOCK_MAX_WORKERS && colleague->behavior_timer_ms >= 1000U) {
                        partner = other;
                        break;
                    }
                }
                if (partner == BUILDING_CLOCK_INVALID_ID && kind == BUILDING_CLOCK_UPKEEP_PLAN) {
                    continue;
                }
            }
            if (kind == BUILDING_CLOCK_UPKEEP_TIGHTEN || kind == BUILDING_CLOCK_UPKEEP_SURVEY) {
                /* Work at a real girder joint/dust patch, separated from the kit.
                 * Reserve the eventual work position before fetching equipment. */
                work.x = (int16_t)(platform->x_end - 23 - (int)(station->rounds_completed % 3U) * 13);
            }
            int best_distance = kind == BUILDING_CLOCK_UPKEEP_SWEEP ? 0 : INT32_MAX;
            building_clock_point_t best = work;
            const int right_margin = partner < simulation->state.worker_count ? 42 : 18;
            for (int16_t x = (int16_t)(platform->x_start + 18); x <= platform->x_end - right_margin; x = (int16_t)(x + 7)) {
                const building_clock_point_t candidate = {x, platform->surface_y};
                const building_clock_point_t other = {(int16_t)(x + 24), candidate.y};
                if (clear_ladders(world, candidate) && clear_position(simulation, candidate, worker_id, partner) &&
                    (partner == BUILDING_CLOCK_INVALID_ID || (clear_ladders(world, other) && clear_position(simulation, other, worker_id, partner))) && abs(x - work.x) < best_distance) {
                    best_distance = abs(x - work.x);
                    best = candidate;
                }
            }
            if (best_distance == INT32_MAX) {
                continue;
            }
            work = best;
            if (!building_clock_incidental_path_safe(simulation, world, worker_id, worker->position, work))
                continue;
            if (kind == BUILDING_CLOCK_UPKEEP_TEA && abs(work.x - station->home.x) > 12) {
                continue;
            }
            if (kind != BUILDING_CLOCK_UPKEEP_SURVEY) {
                station->owner_worker_id = worker_id;
            }
            const bool fetch = kind == BUILDING_CLOCK_UPKEEP_SWEEP || kind == BUILDING_CLOCK_UPKEEP_TIGHTEN || kind == BUILDING_CLOCK_UPKEEP_CHECK_TOOLS;
            start_worker(worker, id, kind, partner, work, fetch);
            worker->incidental_kind = (uint8_t)(event + 1U);
            simulation->incidental_started[event]++;
            simulation->incidental_due_ms[event] = simulation->state.elapsed_ms + building_clock_event_delay(&simulation->worker_random, building_clock_event_defaults.interval_ms[event]);
            if (partner != BUILDING_CLOCK_INVALID_ID) {
                const building_clock_point_t other_position = {(int16_t)(work.x + 24), work.y};
                start_worker(&simulation->state.workers[partner], id, kind, worker_id, other_position, false);
            }
            return true;
        }
    }
    return false;
}

static void finish_worker(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id) {
    building_clock_worker_t* worker = &simulation->state.workers[worker_id];
    const building_clock_platform_t* platform = &world->platforms[worker->site_station_id];
    /* Rejoin the nearest existing broad graph anchor on this continuous
     * platform, not the far end where the round began. Reserve first, then
     * release the old anchor. RETURN still walks every remaining unit. */
    uint8_t best = worker->current_node_id;
    int distance = abs(worker->position.x - world->navigation.nodes[best].position.x);
    for (uint8_t node = 0U; worker->current_job_id == BUILDING_CLOCK_INVALID_ID && node < world->navigation.node_count; node++) {
        const building_clock_point_t point = world->navigation.nodes[node].position;
        if (on_platform(platform, point) && building_clock_navigation_node_capacity(world, node) >= BUILDING_CLOCK_MAX_WORKERS && abs(point.x - worker->position.x) < distance) {
            best = node;
            distance = abs(point.x - worker->position.x);
        }
    }
    if (best != worker->current_node_id) {
        const building_clock_reservation_status_t reserved = building_clock_navigation_reserve_node(world, &simulation->navigation, best, worker_id);
        if (reserved == BUILDING_CLOCK_RESERVATION_ACQUIRED || reserved == BUILDING_CLOCK_RESERVATION_ALREADY_HELD) {
            (void)building_clock_navigation_release_node(world, &simulation->navigation, worker->current_node_id, worker_id);
            worker->current_node_id = best;
        }
    }
    worker->site_activity = BUILDING_CLOCK_UPKEEP_NONE;
    building_clock_incidental_finish(simulation, worker_id, false);
    worker->site_partner_id = BUILDING_CLOCK_INVALID_ID;
    worker->site_station_id = BUILDING_CLOCK_INVALID_ID;
    worker->site_elapsed_ms = 0U;
    worker->behavior_timer_ms = 0U;
    worker->platform_activity_phase = BUILDING_CLOCK_PLATFORM_RETURN;
    worker->platform_motion_remainder_ms = 0U;
    worker->state = BUILDING_CLOCK_WORKER_WALK;
}

void building_clock_upkeep_interrupt(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id) {
    building_clock_worker_t* worker = &simulation->state.workers[worker_id];
    if (worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE) {
        return;
    }
    building_clock_upkeep_station_t* station = &simulation->state.upkeep[worker->site_station_id];
    const uint8_t partner = worker->site_partner_id;
    /* If carried, the tool position was updated alongside the worker. Releasing
     * ownership puts it down here, not magically back at its home bench. */
    if (station->owner_worker_id == worker_id || station->owner_worker_id == partner) {
        station->owner_worker_id = BUILDING_CLOCK_INVALID_ID;
    }
    finish_worker(simulation, world, worker_id);
    if (partner < simulation->state.worker_count && simulation->state.workers[partner].site_partner_id == worker_id) {
        finish_worker(simulation, world, partner);
    }
}

static bool walk_to(building_clock_worker_t* worker, building_clock_point_t point, uint64_t end_ms, uint32_t elapsed_ms) {
    const uint32_t motion = worker->platform_motion_remainder_ms + building_clock_worker_walk_elapsed(worker, end_ms, elapsed_ms);
    const int distance = abs(point.x - worker->position.x);
    int step = (int)(motion / BUILDING_CLOCK_WALK_MS_PER_UNIT);
    worker->platform_motion_remainder_ms = (uint8_t)(motion % BUILDING_CLOCK_WALK_MS_PER_UNIT);
    if (step > distance) {
        step = distance;
    }
    worker->facing = point.x < worker->position.x ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
    worker->position.x = (int16_t)(worker->position.x + (point.x < worker->position.x ? -step : step));
    worker->state = BUILDING_CLOCK_WORKER_WALK;
    return worker->position.x == point.x;
}

bool building_clock_upkeep_advance(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id, uint32_t elapsed_ms) {
    building_clock_worker_t* worker = &simulation->state.workers[worker_id];
    if (worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE) {
        return false;
    }
    if (!building_clock_incidental_path_safe(simulation, world, worker_id, worker->position, worker->platform_activity_position)) {
        building_clock_upkeep_interrupt(simulation, world, worker_id);
        return false;
    }
    building_clock_upkeep_station_t* station = &simulation->state.upkeep[worker->site_station_id];
    worker->site_elapsed_ms = (uint16_t)(worker->site_elapsed_ms + elapsed_ms);
    switch (worker->site_phase) {
    case BUILDING_CLOCK_UPKEEP_FETCH:
        if (walk_to(worker, station->tool_position, simulation->state.elapsed_ms, elapsed_ms)) {
            worker->site_phase = BUILDING_CLOCK_UPKEEP_PICK_UP;
            worker->site_elapsed_ms = 0U;
        }
        break;
    case BUILDING_CLOCK_UPKEEP_PICK_UP:
        worker->state = BUILDING_CLOCK_WORKER_INSPECT;
        if (worker->site_elapsed_ms >= PICKUP_MS) {
            worker->site_phase = BUILDING_CLOCK_UPKEEP_APPROACH;
            worker->site_elapsed_ms = 0U;
        }
        break;
    case BUILDING_CLOCK_UPKEEP_APPROACH:
        if (walk_to(worker, worker->platform_activity_position, simulation->state.elapsed_ms, elapsed_ms)) {
            worker->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
            worker->site_elapsed_ms = 0U;
        }
        break;
    case BUILDING_CLOCK_UPKEEP_WORK: {
        worker->state = worker->site_activity == BUILDING_CLOCK_UPKEEP_SWEEP     ? BUILDING_CLOCK_WORKER_CLEAR_DEBRIS
                        : worker->site_activity == BUILDING_CLOCK_UPKEEP_TIGHTEN ? BUILDING_CLOCK_WORKER_HAMMER
                        : worker->site_activity == BUILDING_CLOCK_UPKEEP_TEA     ? BUILDING_CLOCK_WORKER_DRINK
                                                                                 : BUILDING_CLOCK_WORKER_INSPECT;
        if (worker->site_activity == BUILDING_CLOCK_UPKEEP_SWEEP) {
            worker->facing = BUILDING_CLOCK_FACING_RIGHT;
        }
        worker->action_phase = (uint8_t)((worker->site_elapsed_ms / 180U) % 8U);
        if (worker->site_partner_id < simulation->state.worker_count) {
            building_clock_worker_t* partner = &simulation->state.workers[worker->site_partner_id];
            worker->facing = partner->position.x < worker->position.x ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
            if (partner->site_phase != BUILDING_CLOCK_UPKEEP_WORK) {
                worker->state = BUILDING_CLOCK_WORKER_WATCH;
                if (worker->site_elapsed_ms > MEETING_PATIENCE_MS) {
                    building_clock_upkeep_interrupt(simulation, world, worker_id);
                }
                break;
            }
            /* Both start the conversation when the second arrives, not while
             * the first is standing alone. Only the station owner times it. */
            if (station->owner_worker_id != worker_id) {
                break;
            }
            const uint16_t together_ms = worker->site_elapsed_ms < partner->site_elapsed_ms ? worker->site_elapsed_ms : partner->site_elapsed_ms;
            if (together_ms < MEETING_MS) {
                break;
            }
            station->rounds_completed++;
            building_clock_incidental_finish(simulation, worker_id, true);
            building_clock_upkeep_interrupt(simulation, world, worker_id);
            break;
        }
        if (worker->site_elapsed_ms >= WORK_MS) {
            building_clock_incidental_finish(simulation, worker_id, true);
            if (worker->site_activity == BUILDING_CLOCK_UPKEEP_SWEEP) {
                const int patch = (world->platforms[worker->site_station_id].x_end - 34 - worker->position.x) / 13;
                if (patch >= 0 && patch < 3) {
                    station->dust_mask &= (uint8_t)~(1U << (unsigned)patch);
                }
            } else if (worker->site_activity == BUILDING_CLOCK_UPKEEP_TIGHTEN) {
                station->loose_joint = 0U;
            }
            if (worker->site_activity == BUILDING_CLOCK_UPKEEP_TEA || worker->site_activity == BUILDING_CLOCK_UPKEEP_SURVEY) {
                station->rounds_completed++;
                building_clock_upkeep_interrupt(simulation, world, worker_id);
            } else {
                worker->site_phase = BUILDING_CLOCK_UPKEEP_RETURN_TOOL;
                worker->site_elapsed_ms = 0U;
            }
        }
        break;
    }
    case BUILDING_CLOCK_UPKEEP_RETURN_TOOL:
        if (walk_to(worker, station->home, simulation->state.elapsed_ms, elapsed_ms)) {
            worker->site_phase = BUILDING_CLOCK_UPKEEP_PUT_DOWN;
            worker->site_elapsed_ms = 0U;
        }
        break;
    case BUILDING_CLOCK_UPKEEP_PUT_DOWN:
        worker->state = BUILDING_CLOCK_WORKER_INSPECT;
        if (worker->site_elapsed_ms >= PICKUP_MS) {
            station->tool_position = station->home;
            station->rounds_completed++;
            building_clock_upkeep_interrupt(simulation, world, worker_id);
        }
        break;
    default:
        building_clock_upkeep_interrupt(simulation, world, worker_id);
        break;
    }
    if (worker->site_activity >= BUILDING_CLOCK_UPKEEP_SWEEP && worker->site_activity <= BUILDING_CLOCK_UPKEEP_CHECK_TOOLS && worker->site_phase >= BUILDING_CLOCK_UPKEEP_APPROACH) {
        station->tool_position = worker->position;
    }
    return true;
}
