#include "building_clock_accidents.h"

#include <stdlib.h>
#include <string.h>

#include "building_clock_events.h"
#include "building_clock_geometry.h"
#include "building_clock_upkeep.h"

#define REPLACEMENT_DELAY_MS 1400U
#define DEPARTURE_DELAY_MS 900U

static uint32_t varied_interval(building_clock_simulation_t* s, uint32_t interval) {
    const uint32_t variation = interval / 5U;
    /* Saturation bounds configuration arithmetic, not the simulation clock. */
    const uint32_t safe = interval > UINT32_MAX - variation - 1U ? UINT32_MAX - variation - 1U : interval;
    return building_clock_random_range(&s->accident_random, safe - variation, safe + variation + 1U);
}

static uint32_t next_interval(building_clock_simulation_t* s) {
    return varied_interval(s, s->accident_interval_ms);
}

void building_clock_accidents_init(building_clock_simulation_t* s, const building_clock_world_t* world) {
    building_clock_random_init(&s->accident_random, building_clock_random_derive_seed(world->replay.root_seed, BUILDING_CLOCK_RANDOM_ACCIDENTS));
    s->accident_interval_ms = building_clock_event_defaults.fatal_interval_ms;
    s->state.accident.worker_id = BUILDING_CLOCK_INVALID_ID;
    s->state.accident.entry_node_id = BUILDING_CLOCK_INVALID_ID;
    s->accident_inspection_job_id = BUILDING_CLOCK_INVALID_ID;
    s->accident_inspection_node_id = BUILDING_CLOCK_INVALID_ID;
    s->state.accident.next_start_ms = s->state.elapsed_ms + next_interval(s);
    s->incident_policy = building_clock_event_defaults.incidents;
    s->state.balance_events.next_start_ms = s->state.elapsed_ms + varied_interval(s, s->incident_policy.balance_interval_ms);
}

bool building_clock_incidents_set_policy(building_clock_simulation_t* s, const building_clock_incident_policy_t* p) {
    if (s == NULL || p == NULL || p->balance_interval_ms > 86400000U || p->recovery_min_ms < 2000U || p->recovery_max_ms > 3000U || p->recovery_max_ms < p->recovery_min_ms || p->edge_distance > 24U ||
        p->edge_fall_per_mille > 1000U || p->bottle_edge_fall_per_mille > 1000U || p->retaliation_per_mille > 1000U)
        return false;
    s->incident_policy = *p;
    s->state.balance_events.next_start_ms = s->state.elapsed_ms + varied_interval(s, p->balance_interval_ms);
    s->state.balance_events.risk_fraction = 0U;
    return true;
}

bool building_clock_accidents_set_interval(building_clock_simulation_t* s, uint32_t mean_ms) {
    if (s == NULL || mean_ms > 86400000U)
        return false;
    s->accident_interval_ms = mean_ms;
    s->state.accident.next_start_ms = s->state.elapsed_ms + next_interval(s);
    return true;
}

static bool safe_column(const building_clock_world_t* world, int x, int top, int bottom) {
    for (uint8_t id = 0U; id < BUILDING_CLOCK_DIGIT_COUNT; id++) {
        const building_clock_rect_t r = world->digit_work_areas[id].hazard_area;
        if (x >= r.x - 12 && x < r.x + r.width + 12 && bottom >= r.y && top < r.y + r.height)
            return false;
    }
    return true;
}

static bool free_worker(const building_clock_simulation_t* s, uint8_t id) {
    const building_clock_worker_t* w = &s->state.workers[id];
    if (w->presence != BUILDING_CLOCK_WORKER_PRESENT || w->balance.duration_ms != 0U || w->current_job_id != BUILDING_CLOCK_INVALID_ID || w->carried_load_id != BUILDING_CLOCK_INVALID_ID ||
        w->carried_debris_id != BUILDING_CLOCK_INVALID_ID || w->rope.phase != BUILDING_CLOCK_ROPE_NONE || w->route_purpose != BUILDING_CLOCK_WORKER_ROUTE_NONE ||
        w->reserved_edge_id != BUILDING_CLOCK_INVALID_EDGE_ID || w->tended_builder_id != BUILDING_CLOCK_INVALID_ID)
        return false;
    for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
        const building_clock_job_t* j = &s->state.jobs[job];
        if (j->status != BUILDING_CLOCK_JOB_UNUSED && j->status != BUILDING_CLOCK_JOB_COMPLETE && j->status != BUILDING_CLOCK_JOB_CANCELLED && j->reserved_worker_id == id)
            return false;
    }
    for (uint8_t load = 0U; load < BUILDING_CLOCK_MAX_LOADS; load++)
        if (s->state.loads[load].status != BUILDING_CLOCK_LOAD_UNUSED && s->state.loads[load].carrier_worker_id == id)
            return false;
    for (uint8_t debris = 0U; debris < BUILDING_CLOCK_MAX_DEBRIS_PIECES; debris++)
        if ((s->state.debris[debris].status == BUILDING_CLOCK_DEBRIS_RESERVED || s->state.debris[debris].status == BUILDING_CLOCK_DEBRIS_CARRIED) && s->state.debris[debris].reserved_worker_id == id)
            return false;
    for (uint8_t cart = 0U; cart < s->state.cart_count; cart++)
        if (s->state.carts[cart].operator_worker_id == id)
            return false;
    for (uint8_t crane = 0U; crane < s->state.crane_count; crane++)
        if (s->state.cranes[crane].operator_worker_id == id)
            return false;
    for (uint8_t lift = 0U; lift < s->state.lift_count; lift++)
        if ((s->state.lifts[lift].worker_occupancy_mask & (uint16_t)(1U << id)) != 0U)
            return false;
    return true;
}

bool building_clock_retaliation_claims_worker(const building_clock_simulation_t* s, uint8_t id) {
    const building_clock_retaliation_t* r = &s->state.retaliation;
    if (r->phase == BUILDING_CLOCK_RETALIATION_IDLE || id >= s->state.worker_count)
        return false;
    const uint8_t incarnation = s->state.workers[id].incarnation;
    return (id == r->attacker_id && incarnation == r->attacker_incarnation) || (id == r->thrower_id && incarnation == r->thrower_incarnation);
}

building_clock_point_t building_clock_accident_fall_position(const building_clock_accident_t* a, uint32_t elapsed_ms) {
    const uint32_t t = elapsed_ms < a->fall_ms ? elapsed_ms : a->fall_ms;
    const uint32_t drift = t < 180U ? t : 180U;
    building_clock_point_t p = {(int16_t)(a->ledge.x + a->direction * 8 * (int)drift / 180), (int16_t)(a->ledge.y + (int64_t)320 * t * t / 1000000)};
    if (elapsed_ms >= a->fall_ms)
        p = a->impact;
    return p;
}

static bool trigger_worker(building_clock_simulation_t* s, const building_clock_world_t* world, building_clock_afterlife_t fate, uint8_t selected, bool probe, bool at_edge) {
    if (s == NULL || world == NULL || fate > BUILDING_CLOCK_AFTERLIFE_HELL || s->state.accident.phase != BUILDING_CLOCK_ACCIDENT_IDLE || s->state.retaliation.phase >= BUILDING_CLOCK_RETALIATION_ANGRY)
        return false;
    for (uint8_t worker = 0U; worker < s->state.worker_count; worker++) {
        if (selected != BUILDING_CLOCK_INVALID_ID && worker != selected)
            continue;
        if ((building_clock_retaliation_claims_worker(s, worker) && !at_edge) || !free_worker(s, worker) ||
            !building_clock_incident_path_safe(s, world, worker, s->state.workers[worker].position, s->state.workers[worker].position))
            continue;
        building_clock_worker_t* w = &s->state.workers[worker];
        for (uint8_t platform = 0U; platform < world->platform_count; platform++) {
            const building_clock_platform_t* p = &world->platforms[platform];
            if (w->position.y != p->surface_y || w->position.x < p->x_start || w->position.x > p->x_end)
                continue;
            for (int direction = -1; direction <= 1; direction += 2) {
                const int edge = direction < 0 ? p->x_start : p->x_end;
                const int x = edge + direction * 8;
                if (abs(edge - w->position.x) > (at_edge ? s->incident_policy.edge_distance : 96) || x < 12 || x >= BUILDING_CLOCK_WORLD_WIDTH - 12)
                    continue;
                int landing = BUILDING_CLOCK_WORLD_HEIGHT;
                uint8_t floor_id = BUILDING_CLOCK_INVALID_ID;
                for (uint8_t below = 0U; below < world->platform_count; below++) {
                    const building_clock_platform_t* floor = &world->platforms[below];
                    if (floor->surface_y > p->surface_y && floor->surface_y < landing && x >= floor->x_start + 3 && x <= floor->x_end - 3) {
                        landing = floor->surface_y;
                        floor_id = below;
                    }
                }
                if (landing - p->surface_y < 48 || landing >= world->date_band.y || !safe_column(world, x, p->surface_y, landing))
                    continue;
                if (!building_clock_incident_path_safe(s, world, worker, w->position, (building_clock_point_t){(int16_t)x, (int16_t)landing}))
                    continue;
                if (probe)
                    return true; /* Read-only opportunity check, including geometry. */
                building_clock_accident_t* a = &s->state.accident;
                const uint32_t started = a->started + 1U, deaths = a->deaths, replacements = a->replacements, aborted = a->aborted;
                memset(a, 0, sizeof(*a));
                a->started = started;
                a->deaths = deaths;
                a->replacements = replacements;
                a->aborted = aborted;
                a->worker_id = worker;
                a->entry_node_id = BUILDING_CLOCK_INVALID_ID;
                a->seed = building_clock_random_next(&s->accident_random);
                a->heaven = fate == BUILDING_CLOCK_AFTERLIFE_HEAVEN || (fate == BUILDING_CLOCK_AFTERLIFE_AUTO && (a->seed & 1U) != 0U);
                a->start = w->position;
                a->ledge = (building_clock_point_t){(int16_t)edge, p->surface_y};
                a->impact = (building_clock_point_t){(int16_t)x, (int16_t)landing};
                a->impact_left = world->platforms[floor_id].x_start;
                a->impact_right = world->platforms[floor_id].x_end;
                a->appearance = (uint8_t)((worker + w->incarnation) % 2U);
                a->direction = (int8_t)direction;
                a->approach_ms = (uint32_t)abs(edge - w->position.x) * BUILDING_CLOCK_WALK_MS_PER_UNIT;
                uint32_t low = 0U, high = 2000U;
                while (low < high) {
                    const uint32_t mid = (low + high) / 2U;
                    if ((int64_t)320 * mid * mid >= (int64_t)(landing - p->surface_y) * 1000000)
                        high = mid;
                    else
                        low = mid + 1U;
                }
                a->fall_ms = low;
                a->impact_ms = a->approach_ms + BUILDING_CLOCK_ACCIDENT_STUMBLE_MS + a->fall_ms;
                a->phase = BUILDING_CLOCK_ACCIDENT_APPROACH;
                building_clock_upkeep_interrupt(s, world, worker);
                building_clock_incidental_finish(s, worker, false);
                building_clock_navigation_release_owner(&s->navigation, worker);
                for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
                    building_clock_job_t* j = &s->state.jobs[job];
                    if (j->reserved_worker_id == worker && (j->status == BUILDING_CLOCK_JOB_COMPLETE || j->status == BUILDING_CLOCK_JOB_CANCELLED))
                        j->reserved_worker_id = BUILDING_CLOCK_INVALID_ID;
                }
                w->presence = BUILDING_CLOCK_WORKER_ACCIDENT;
                w->state = BUILDING_CLOCK_WORKER_WATCH;
                w->platform_activity_phase = BUILDING_CLOCK_PLATFORM_NONE;
                w->route_node_count = w->route_edge_count = w->route_node_index = 0U;
                w->recovery_recalled = false;
                w->reserved_destination_node_id = BUILDING_CLOCK_INVALID_ID;
                w->passing_side = 0;
                w->facing = direction < 0 ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
                return true;
            }
        }
    }
    return false;
}

bool building_clock_accidents_trigger(building_clock_simulation_t* s, const building_clock_world_t* world, building_clock_afterlife_t fate) {
    return trigger_worker(s, world, fate, BUILDING_CLOCK_INVALID_ID, false, false);
}

static bool in_danger(const building_clock_simulation_t* s, const building_clock_worker_t* w) {
    if (w->route_purpose == BUILDING_CLOCK_WORKER_ROUTE_EVACUATION)
        return true;
    for (uint8_t id = 0U; id < s->state.hazard_count; id++) {
        const building_clock_rect_t r = s->state.hazards[id].area;
        if (w->position.x >= r.x && w->position.x < r.x + r.width && w->position.y >= r.y && w->position.y < r.y + r.height)
            return true;
    }
    return false;
}

static bool on_platform(const building_clock_world_t* world, building_clock_point_t p) {
    for (uint8_t id = 0U; id < world->platform_count; id++) {
        const building_clock_platform_t* floor = &world->platforms[id];
        if (p.y == floor->surface_y && p.x >= floor->x_start && p.x <= floor->x_end)
            return true;
    }
    return false;
}

bool building_clock_balance_trigger(building_clock_simulation_t* s, const building_clock_world_t* world, uint8_t id, building_clock_balance_cause_t cause) {
    if (s == NULL || world == NULL || id >= s->state.worker_count || cause <= BUILDING_CLOCK_BALANCE_NONE || cause > BUILDING_CLOCK_BALANCE_BOTTLE_HEAD)
        return false;
    building_clock_worker_t* w = &s->state.workers[id];
    if (w->presence != BUILDING_CLOCK_WORKER_PRESENT || w->balance.duration_ms != 0U || in_danger(s, w) ||
        (building_clock_retaliation_claims_worker(s, id) && s->state.retaliation.phase != BUILDING_CLOCK_RETALIATION_RECOVER) ||
        !building_clock_incident_path_safe(s, world, id, w->position, w->position))
        return false;
    const bool can_fall = trigger_worker(s, world, BUILDING_CLOCK_AFTERLIFE_AUTO, id, true, true);
    uint32_t chance = cause == BUILDING_CLOCK_BALANCE_STUMBLE ? s->incident_policy.edge_fall_per_mille : s->incident_policy.bottle_edge_fall_per_mille;
    /* Spontaneous starts already use drunken exposure. A physical hit has no
     * probabilistic start, so its conditional fall chance gets the multiplier
     * instead. Never multiply both links of the same incident chain. */
    if (cause != BUILDING_CLOCK_BALANCE_STUMBLE && w->drunk_until_ms > s->state.elapsed_ms) {
        chance *= 2U;
        if (chance > 950U)
            chance = 950U; /* Even a drunken victim can recover. */
    }
    if (w->site_activity == BUILDING_CLOCK_UPKEEP_NONE)
        building_clock_incidental_finish(s, id, false);
    /* A replay must not depend on initializer-expression evaluation order. */
    const uint16_t duration = (uint16_t)building_clock_random_range(&s->accident_random, s->incident_policy.recovery_min_ms, (uint32_t)s->incident_policy.recovery_max_ms + 1U);
    const bool fall_pending = can_fall && building_clock_random_bounded(&s->accident_random, 1000U) < chance;
    w->balance = (building_clock_balance_t){
        .started_ms = s->state.elapsed_ms, .duration_ms = duration, .cause = (uint8_t)cause, .direction = w->facing == BUILDING_CLOCK_FACING_LEFT ? -1 : 1, .fall_pending = fall_pending};
    s->state.balance_events.started++;
    return true;
}

void building_clock_balance_step(building_clock_simulation_t* s, const building_clock_world_t* world) {
    for (uint8_t id = 0U; id < s->state.worker_count; id++) {
        building_clock_worker_t* w = &s->state.workers[id];
        if (w->balance.duration_ms == 0U)
            continue;
        if (w->presence != BUILDING_CLOCK_WORKER_PRESENT || in_danger(s, w) || !building_clock_incident_path_safe(s, world, id, w->position, w->position)) {
            w->balance.duration_ms = 0U;
            s->state.balance_events.interrupted++;
        } else if (s->state.elapsed_ms - w->balance.started_ms >= w->balance.duration_ms) {
            const bool fall = w->balance.fall_pending;
            w->balance.duration_ms = 0U;
            if (fall && trigger_worker(s, world, BUILDING_CLOCK_AFTERLIFE_AUTO, id, false, true))
                s->state.balance_events.falls++;
            else
                s->state.balance_events.recovered++;
        }
    }
}

static void offer_retaliation(building_clock_simulation_t* s, const building_clock_world_t* world, uint8_t owner, const building_clock_bottle_throw_t* bottle) {
    building_clock_retaliation_t* r = &s->state.retaliation;
    if (bottle->hit_kind != BUILDING_CLOCK_BALANCE_BOTTLE_HEAD || s->incident_policy.retaliation_per_mille == 0U || r->phase != BUILDING_CLOCK_RETALIATION_IDLE ||
        !building_clock_incident_path_safe(s, world, owner, s->state.workers[owner].position, s->state.workers[bottle->hit_worker_id].position) ||
        s->state.workers[owner].incarnation != bottle->thrower_incarnation || s->state.workers[bottle->hit_worker_id].balance.cause != BUILDING_CLOCK_BALANCE_BOTTLE_HEAD ||
        s->state.workers[bottle->hit_worker_id].balance.duration_ms == 0U)
        return;
    if (building_clock_random_bounded(&s->accident_random, 1000U) >= s->incident_policy.retaliation_per_mille)
        return;
    r->phase = BUILDING_CLOCK_RETALIATION_RECOVER;
    r->started_ms = s->state.elapsed_ms;
    r->phase_elapsed_ms = 0U;
    r->attacker_id = bottle->hit_worker_id;
    r->thrower_id = owner;
    r->attacker_incarnation = bottle->hit_incarnation;
    r->thrower_incarnation = bottle->thrower_incarnation;
    r->repetitions = (uint8_t)building_clock_random_range(&s->accident_random, 7U, 22U);
    r->started++;
}

static void release_retaliation_worker(building_clock_simulation_t* s, const building_clock_world_t* world, uint8_t id, uint8_t incarnation) {
    if (id >= s->state.worker_count)
        return;
    building_clock_worker_t* w = &s->state.workers[id];
    if (w->incarnation != incarnation || w->route_purpose != BUILDING_CLOCK_WORKER_ROUTE_RETALIATION)
        return;
    /* Finish an occupied edge normally, including releasing both reservations.
     * A minute recall may discard the rest of the route at the next node. */
    w->route_purpose = BUILDING_CLOCK_WORKER_ROUTE_SITE_ENTRY;
    if (w->reserved_edge_id == BUILDING_CLOCK_INVALID_EDGE_ID && w->route_node_index >= w->route_edge_count) {
        w->route_purpose = BUILDING_CLOCK_WORKER_ROUTE_NONE;
        w->route_node_count = w->route_edge_count = w->route_node_index = 0U;
        if (w->current_node_id < world->navigation.node_count &&
            (w->position.x != world->navigation.nodes[w->current_node_id].position.x || w->position.y != world->navigation.nodes[w->current_node_id].position.y))
            w->platform_activity_phase = BUILDING_CLOCK_PLATFORM_RETURN;
    }
    w->state = BUILDING_CLOCK_WORKER_CHOOSE_JOB;
    if (w->reserved_edge_id < world->navigation.edge_count)
        w->state = world->navigation.edges[w->reserved_edge_id].kind == BUILDING_CLOCK_NAV_EDGE_CLIMB ? BUILDING_CLOCK_WORKER_CLIMB : BUILDING_CLOCK_WORKER_WALK;
}

static void cancel_retaliation(building_clock_simulation_t* s, const building_clock_world_t* world) {
    building_clock_retaliation_t* r = &s->state.retaliation;
    release_retaliation_worker(s, world, r->attacker_id, r->attacker_incarnation);
    release_retaliation_worker(s, world, r->thrower_id, r->thrower_incarnation);
    r->phase = BUILDING_CLOCK_RETALIATION_IDLE;
    r->cancelled++;
}

static uint8_t meeting_platform(const building_clock_world_t* world, building_clock_point_t a, building_clock_point_t b) {
    for (uint8_t id = 0U; id < world->platform_count; id++) {
        const building_clock_platform_t* p = &world->platforms[id];
        /* Endpoints are real standing positions too. The approach below walks
         * both workers inward when needed, leaving room for two distinct poses. */
        if (p->x_end - p->x_start >= 32 && a.y == p->surface_y && b.y == p->surface_y && a.x >= p->x_start && a.x <= p->x_end && b.x >= p->x_start && b.x <= p->x_end)
            return id;
    }
    return BUILDING_CLOCK_INVALID_ID;
}

static bool plan_retaliation_approach(building_clock_simulation_t* s, const building_clock_world_t* world) {
    building_clock_retaliation_t* r = &s->state.retaliation;
    building_clock_worker_t* a = &s->state.workers[r->attacker_id];
    building_clock_worker_t* b = &s->state.workers[r->thrower_id];
    const uint8_t platform_id = meeting_platform(world, a->position, b->position);
    if (platform_id != BUILDING_CLOCK_INVALID_ID) {
        const building_clock_platform_t* platform = &world->platforms[platform_id];
        const int left = platform->x_start + 8, right = platform->x_end - 8;
        building_clock_point_t target = b->position;
        if (target.x < left)
            target.x = (int16_t)left;
        if (target.x > right)
            target.x = (int16_t)right;
        int side = a->position.x < b->position.x ? -1 : 1;
        if (target.x + side * 16 < left || target.x + side * 16 > right)
            side = -side;
        if (side > 0 && target.x + 16 > right)
            target.x = (int16_t)(right - 16);
        if (side < 0 && target.x - 16 < left)
            target.x = (int16_t)(left + 16);
        const building_clock_point_t approach = {(int16_t)(target.x + side * 16), target.y};
        if (!building_clock_incident_path_safe(s, world, r->attacker_id, a->position, approach) || !building_clock_incident_path_safe(s, world, r->thrower_id, b->position, target))
            return false;
        a->platform_activity_position = approach;
        a->platform_activity_phase = BUILDING_CLOCK_PLATFORM_WALK_OUT;
        a->state = BUILDING_CLOCK_WORKER_WALK;
        if (b->position.x != target.x) {
            b->platform_activity_position = target;
            b->platform_activity_phase = BUILDING_CLOCK_PLATFORM_WALK_OUT;
            b->state = BUILDING_CLOCK_WORKER_WALK;
        }
        return true;
    }
    building_clock_route_t route;
    const building_clock_route_request_t request = {.start_node_id = a->current_node_id, .destination_node_id = b->current_node_id};
    if (building_clock_find_route(world, &s->navigation, &request, &route) != BUILDING_CLOCK_ROUTE_OK || route.edge_count == 0U)
        return false;
    for (unsigned edge = 0U; edge < route.edge_count; edge++)
        if (!building_clock_incident_path_safe(s, world, r->attacker_id, world->navigation.nodes[route.node_ids[edge]].position, world->navigation.nodes[route.node_ids[edge + 1U]].position))
            return false;
    a->destination_node_id = b->current_node_id;
    a->route_node_count = route.node_count;
    a->route_edge_count = route.edge_count;
    a->route_node_index = 0U;
    memcpy(a->route_node_ids, route.node_ids, route.node_count);
    for (uint8_t edge = 0U; edge < route.edge_count; edge++)
        a->route_edge_ids[edge] = (uint8_t)route.edge_ids[edge];
    a->state = BUILDING_CLOCK_WORKER_CHOOSE_JOB;
    return true;
}

/* Disengage only on a real platform, never midway along an edge/rope or with
 * cargo in hand. Existing deliveries and equipment operations finish normally.
 * The pending intent already prevents dispatching any further ordinary jobs. */
static bool prepare_retaliation_participant(building_clock_simulation_t* s, const building_clock_world_t* world, uint8_t id) {
    building_clock_worker_t* w = &s->state.workers[id];
    if (w->balance.duration_ms != 0U || w->reserved_edge_id != BUILDING_CLOCK_INVALID_EDGE_ID || w->rope.phase != BUILDING_CLOCK_ROPE_NONE || w->carried_load_id != BUILDING_CLOCK_INVALID_ID ||
        w->carried_debris_id != BUILDING_CLOCK_INVALID_ID || !on_platform(world, w->position) || w->current_node_id >= world->navigation.node_count ||
        building_clock_navigation_node_capacity(world, w->current_node_id) < 2U)
        return false;
    if (w->current_job_id < BUILDING_CLOCK_MAX_JOBS) {
        const building_clock_job_kind_t kind = s->state.jobs[w->current_job_id].kind;
        if (kind == BUILDING_CLOCK_JOB_OPERATE_CRANE || kind == BUILDING_CLOCK_JOB_OPERATE_LIFT || kind == BUILDING_CLOCK_JOB_PUSH_CART)
            return false;
    }
    for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
        const building_clock_job_t* work = &s->state.jobs[job];
        if (work->reserved_worker_id == id && work->status != BUILDING_CLOCK_JOB_UNUSED && work->status != BUILDING_CLOCK_JOB_COMPLETE && work->status != BUILDING_CLOCK_JOB_CANCELLED)
            (void)building_clock_simulation_cancel_job(s, world, job);
    }
    building_clock_upkeep_interrupt(s, world, id);
    building_clock_incidental_finish(s, id, false);
    /* No reservations in transit remain. Keep the existing broad area anchor
     * and actual feet position; a later approach walks every remaining unit. */
    w->route_purpose = BUILDING_CLOCK_WORKER_ROUTE_NONE;
    w->route_node_count = w->route_edge_count = w->route_node_index = 0U;
    w->tended_builder_id = BUILDING_CLOCK_INVALID_ID;
    if (!free_worker(s, id))
        return false;
    w->platform_activity_phase = BUILDING_CLOCK_PLATFORM_NONE;
    w->state = BUILDING_CLOCK_WORKER_WATCH;
    return true;
}

static void retaliation_death(building_clock_simulation_t* s, const building_clock_world_t* world) {
    building_clock_retaliation_t* r = &s->state.retaliation;
    building_clock_worker_t* w = &s->state.workers[r->thrower_id];
    building_clock_accident_t* death = &s->state.accident;
    const uint32_t started = death->started + 1U, deaths = death->deaths + 1U, replacements = death->replacements, aborted = death->aborted;
    *death = (building_clock_accident_t){.started = started,
                                         .deaths = deaths,
                                         .replacements = replacements,
                                         .aborted = aborted,
                                         .phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH,
                                         .cause = BUILDING_CLOCK_DEATH_RETALIATION,
                                         .worker_id = r->thrower_id,
                                         .entry_node_id = BUILDING_CLOCK_INVALID_ID,
                                         .impact = w->position,
                                         .appearance = (uint8_t)((r->thrower_id + w->incarnation) % 2U)};
    for (uint8_t p = 0U; p < world->platform_count; p++) {
        const building_clock_platform_t* floor = &world->platforms[p];
        if (w->position.y == floor->surface_y && w->position.x >= floor->x_start && w->position.x <= floor->x_end) {
            death->impact_left = floor->x_start;
            death->impact_right = floor->x_end;
            break;
        }
    }
    death->seed = building_clock_random_next(&s->accident_random);
    death->heaven = (death->seed & 1U) != 0U;
    building_clock_navigation_release_owner(&s->navigation, r->thrower_id);
    for (uint8_t id = 0U; id < BUILDING_CLOCK_MAX_JOBS; id++) {
        building_clock_job_t* job = &s->state.jobs[id];
        if (job->reserved_worker_id == r->thrower_id && (job->status == BUILDING_CLOCK_JOB_COMPLETE || job->status == BUILDING_CLOCK_JOB_CANCELLED))
            job->reserved_worker_id = BUILDING_CLOCK_INVALID_ID;
    }
    w->presence = BUILDING_CLOCK_WORKER_ABSENT;
    w->route_purpose = BUILDING_CLOCK_WORKER_ROUTE_NONE;
    w->route_node_count = w->route_edge_count = w->route_node_index = 0U;
    w->platform_activity_phase = BUILDING_CLOCK_PLATFORM_NONE;
    w->state = BUILDING_CLOCK_WORKER_WAIT;
    release_retaliation_worker(s, world, r->attacker_id, r->attacker_incarnation);
    r->completed++;
    r->phase = BUILDING_CLOCK_RETALIATION_IDLE;
}

void building_clock_retaliation_step(building_clock_simulation_t* s, const building_clock_world_t* world, uint32_t delta) {
    building_clock_retaliation_t* r = &s->state.retaliation;
    if (r->phase == BUILDING_CLOCK_RETALIATION_IDLE)
        return;
    if (r->attacker_id >= s->state.worker_count || r->thrower_id >= s->state.worker_count) {
        cancel_retaliation(s, world);
        return;
    }
    building_clock_worker_t* a = &s->state.workers[r->attacker_id];
    building_clock_worker_t* b = &s->state.workers[r->thrower_id];
    if (!building_clock_incident_path_safe(s, world, r->attacker_id, a->position, a->position) || !building_clock_incident_path_safe(s, world, r->thrower_id, b->position, b->position) ||
        (s->state.accident.phase != BUILDING_CLOCK_ACCIDENT_IDLE && r->phase != BUILDING_CLOCK_RETALIATION_RECOVER) || s->state.elapsed_ms - r->started_ms > BUILDING_CLOCK_RETALIATION_TIMEOUT_MS ||
        a->presence != BUILDING_CLOCK_WORKER_PRESENT || b->presence != BUILDING_CLOCK_WORKER_PRESENT || a->incarnation != r->attacker_incarnation || b->incarnation != r->thrower_incarnation ||
        (r->phase != BUILDING_CLOCK_RETALIATION_RECOVER &&
         (a->current_job_id != BUILDING_CLOCK_INVALID_ID || b->current_job_id != BUILDING_CLOCK_INVALID_ID || a->carried_load_id != BUILDING_CLOCK_INVALID_ID ||
          b->carried_load_id != BUILDING_CLOCK_INVALID_ID || a->balance.duration_ms != 0U || b->balance.duration_ms != 0U || a->route_purpose != BUILDING_CLOCK_WORKER_ROUTE_RETALIATION ||
          b->route_purpose != BUILDING_CLOCK_WORKER_ROUTE_RETALIATION))) {
        cancel_retaliation(s, world);
        return;
    }
    r->phase_elapsed_ms += delta;
    if (r->phase == BUILDING_CLOCK_RETALIATION_RECOVER) {
        const bool attacker_ready = prepare_retaliation_participant(s, world, r->attacker_id);
        const bool target_ready = prepare_retaliation_participant(s, world, r->thrower_id);
        if (target_ready)
            b->facing = a->position.x < b->position.x ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
        /* Keep the genuine grievance while an unrelated fall/afterlife owns
         * the shared death slot. Do not overwrite that worker or its replacement. */
        if (!attacker_ready || !target_ready || s->state.accident.phase != BUILDING_CLOCK_ACCIDENT_IDLE) {
            return;
        }
        building_clock_upkeep_interrupt(s, world, r->attacker_id);
        building_clock_upkeep_interrupt(s, world, r->thrower_id);
        building_clock_incidental_finish(s, r->attacker_id, false);
        building_clock_incidental_finish(s, r->thrower_id, false);
        a->route_purpose = b->route_purpose = BUILDING_CLOCK_WORKER_ROUTE_RETALIATION;
        a->route_node_count = a->route_edge_count = a->route_node_index = 0U;
        b->route_node_count = b->route_edge_count = b->route_node_index = 0U;
        b->platform_activity_phase = BUILDING_CLOCK_PLATFORM_NONE;
        a->platform_activity_phase = meeting_platform(world, a->position, b->position) != BUILDING_CLOCK_INVALID_ID ? BUILDING_CLOCK_PLATFORM_NONE : BUILDING_CLOCK_PLATFORM_RETURN;
        a->state = b->state = BUILDING_CLOCK_WORKER_WATCH;
        r->phase = BUILDING_CLOCK_RETALIATION_ANGRY;
        r->phase_elapsed_ms = 0U;
    } else if (r->phase == BUILDING_CLOCK_RETALIATION_ANGRY && r->phase_elapsed_ms >= BUILDING_CLOCK_RETALIATION_ANGER_MS && a->platform_activity_phase == BUILDING_CLOCK_PLATFORM_NONE) {
        if (!plan_retaliation_approach(s, world)) {
            cancel_retaliation(s, world);
            return;
        }
        r->phase = BUILDING_CLOCK_RETALIATION_APPROACH;
        r->phase_elapsed_ms = 0U;
    } else if (r->phase == BUILDING_CLOCK_RETALIATION_APPROACH) {
        b->facing = a->position.x < b->position.x ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
        if (a->route_node_index < a->route_edge_count &&
            !building_clock_incident_path_safe(s, world, r->attacker_id, a->position, world->navigation.nodes[a->route_node_ids[a->route_node_index + 1U]].position)) {
            cancel_retaliation(s, world);
            return;
        }
        const uint8_t platform_id = meeting_platform(world, a->position, b->position);
        if (platform_id != BUILDING_CLOCK_INVALID_ID && (a->reserved_edge_id == BUILDING_CLOCK_INVALID_EDGE_ID || world->navigation.edges[a->reserved_edge_id].kind == BUILDING_CLOCK_NAV_EDGE_WALK)) {
            const building_clock_platform_t* platform = &world->platforms[platform_id];
            if (abs(a->position.x - b->position.x) <= 16 && abs(a->position.x - b->position.x) >= 10 && a->position.x >= platform->x_start + 8 && a->position.x <= platform->x_end - 8 &&
                b->position.x >= platform->x_start + 8 && b->position.x <= platform->x_end - 8 && a->platform_activity_phase != BUILDING_CLOCK_PLATFORM_WALK_OUT &&
                b->platform_activity_phase != BUILDING_CLOCK_PLATFORM_WALK_OUT) {
                a->platform_activity_phase = BUILDING_CLOCK_PLATFORM_NONE;
                b->platform_activity_phase = BUILDING_CLOCK_PLATFORM_NONE;
                a->facing = a->position.x < b->position.x ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
                b->facing = a->facing == BUILDING_CLOCK_FACING_RIGHT ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
                a->state = b->state = BUILDING_CLOCK_WORKER_WATCH;
                r->phase = BUILDING_CLOCK_RETALIATION_STRIKE;
                r->phase_elapsed_ms = 0U;
            } else if (a->reserved_edge_id == BUILDING_CLOCK_INVALID_EDGE_ID && a->route_node_index >= a->route_edge_count && a->platform_activity_phase != BUILDING_CLOCK_PLATFORM_WALK_OUT)
                (void)plan_retaliation_approach(s, world);
        }
    } else if (r->phase == BUILDING_CLOCK_RETALIATION_STRIKE && r->phase_elapsed_ms >= (uint32_t)r->repetitions * BUILDING_CLOCK_RETALIATION_STRIKE_MS) {
        r->phase = BUILDING_CLOCK_RETALIATION_FALL;
        r->phase_elapsed_ms = 0U;
    } else if (r->phase == BUILDING_CLOCK_RETALIATION_FALL && r->phase_elapsed_ms >= BUILDING_CLOCK_RETALIATION_FALL_MS)
        retaliation_death(s, world);
}

void building_clock_bottles_step(building_clock_simulation_t* s, const building_clock_world_t* world, const building_clock_point_t previous_positions[BUILDING_CLOCK_MAX_WORKERS],
                                 uint16_t previous_present_mask, uint32_t delta) {
    if (!s->incident_policy.bottle_collisions || delta == 0U)
        return;
    bool flying = false;
    for (uint8_t owner = 0U; owner < s->state.worker_count; owner++) {
        const building_clock_bottle_throw_t* b = &s->state.bottle_throws[owner];
        flying |=
            b->direction != 0 && b->hit_kind == BUILDING_CLOCK_BALANCE_NONE && b->elapsed_ms <= s->state.elapsed_ms && s->state.elapsed_ms - b->elapsed_ms <= BUILDING_CLOCK_BOTTLE_FLIGHT_MS + delta;
    }
    if (!flying)
        return;
    building_clock_point_t current[BUILDING_CLOCK_MAX_WORKERS];
    for (uint8_t id = 0U; id < s->state.worker_count; id++)
        current[id] = building_clock_worker_presentation_position(world, &s->state, id);
    const uint64_t previous_time = s->state.elapsed_ms >= delta ? s->state.elapsed_ms - delta : 0U;
    for (uint8_t owner = 0U; owner < s->state.worker_count; owner++) {
        building_clock_bottle_throw_t* b = &s->state.bottle_throws[owner];
        if (b->direction == 0 || b->hit_kind != BUILDING_CLOCK_BALANCE_NONE || b->elapsed_ms > s->state.elapsed_ms || s->state.elapsed_ms - b->elapsed_ms > BUILDING_CLOCK_BOTTLE_FLIGHT_MS + delta)
            continue;
        const uint32_t first = previous_time > b->elapsed_ms ? (uint32_t)(previous_time - b->elapsed_ms) : 0U;
        const building_clock_bottle_landing_t landing = building_clock_bottle_landing(world, b->origin, b->direction);
        uint32_t last = (uint32_t)(s->state.elapsed_ms - b->elapsed_ms);
        if (last >= landing.elapsed_ms)
            last = (uint32_t)landing.elapsed_ms - 1U; /* A solid surface wins over any worker below it. */
        /* At 5-ms spacing the fastest in-world bottle moves under five pixels;
         * expanded head/body rectangles cannot be tunnelled through. Worker
         * anchors interpolate over the same quantum, including passing lanes. */
        for (uint32_t age = first; age <= last;) {
            const building_clock_point_t p = building_clock_bottle_position(b->origin, b->direction, age);
            const uint32_t offset = (uint32_t)(b->elapsed_ms + age - previous_time);
            for (uint8_t id = 0U; id < s->state.worker_count; id++) {
                const building_clock_worker_t* w = &s->state.workers[id];
                if (id == owner || (previous_present_mask & (uint16_t)(1U << id)) == 0U || w->presence != BUILDING_CLOCK_WORKER_PRESENT)
                    continue;
                const int x = previous_positions[id].x + (current[id].x - previous_positions[id].x) * (int)offset / (int)delta;
                const int y = previous_positions[id].y + (current[id].y - previous_positions[id].y) * (int)offset / (int)delta;
                const int crouch = w->state == BUILDING_CLOCK_WORKER_REST ? 5 : 0;
                /* The old 16x25 catch-all rectangle called almost everything
                 * a head hit. Use the actual small head and wider torso/arms;
                 * the bottle's two-pixel footprint supplies one pixel of margin. */
                const bool head = abs(p.x - x) <= 4 && p.y >= y - 19 + crouch && p.y <= y - 12 + crouch;
                const bool body = abs(p.x - x) <= 7 && p.y >= y - 11 + crouch && p.y <= y;
                if (!head && !body)
                    continue;
                const building_clock_balance_cause_t kind = head ? BUILDING_CLOCK_BALANCE_BOTTLE_HEAD : BUILDING_CLOCK_BALANCE_BOTTLE_BODY;
                b->hit_kind = (uint8_t)kind;
                b->hit_worker_id = id;
                b->hit_incarnation = w->incarnation;
                b->hit_age_ms = (uint16_t)age;
                b->hit_position = p;
                s->state.balance_events.bottle_hits++;
                s->state.balance_events.head_hits += kind == BUILDING_CLOCK_BALANCE_BOTTLE_HEAD ? 1U : 0U;
                if (building_clock_balance_trigger(s, world, id, kind)) {
                    s->state.workers[id].balance.started_ms = b->elapsed_ms + age;
                    s->state.workers[id].balance.direction = (int8_t)-b->direction;
                }
                offer_retaliation(s, world, owner, b);
                break;
            }
            if (b->hit_kind != BUILDING_CLOCK_BALANCE_NONE || age == last)
                break;
            age = last - age < 5U ? last : age + 5U;
        }
    }
}

static void advance_exposure(uint64_t* next, uint16_t* fraction, uint64_t now, uint32_t delta, unsigned count, unsigned drunk) {
    if (count != 0U && drunk != 0U && *next > now) {
        const uint64_t extra = *fraction + (uint64_t)delta * drunk * 65536U / count;
        *fraction = (uint16_t)(extra % 65536U);
        const uint64_t credit = extra / 65536U, left = *next - now;
        *next -= credit < left ? credit : left;
    }
}

static void automatic_balance(building_clock_simulation_t* s, const building_clock_world_t* world, uint32_t delta) {
    building_clock_balance_events_t* events = &s->state.balance_events;
    if (s->incident_policy.balance_interval_ms == 0U)
        return;
    bool drunken_exposure = false;
    for (uint8_t id = 0U; id < s->state.worker_count; id++)
        drunken_exposure |= s->state.workers[id].drunk_until_ms > s->state.elapsed_ms;
    if (!drunken_exposure && s->state.elapsed_ms < events->next_start_ms)
        return;
    unsigned count = 0U, drunk = 0U;
    uint16_t eligible = 0U;
    for (uint8_t id = 0U; id < s->state.worker_count; id++) {
        if (!building_clock_retaliation_claims_worker(s, id) && free_worker(s, id) && on_platform(world, s->state.workers[id].position) &&
            building_clock_incident_path_safe(s, world, id, s->state.workers[id].position, s->state.workers[id].position)) {
            eligible |= (uint16_t)(1U << id);
            count++;
            drunk += s->state.workers[id].drunk_until_ms > s->state.elapsed_ms ? 1U : 0U;
        }
    }
    advance_exposure(&events->next_start_ms, &events->risk_fraction, s->state.elapsed_ms, delta, count, drunk);
    if (s->state.elapsed_ms < events->next_start_ms)
        return;
    if (count != 0U) {
        uint32_t choice = building_clock_random_bounded(&s->accident_random, count + drunk);
        for (uint8_t id = 0U; id < s->state.worker_count; id++) {
            if ((eligible & (uint16_t)(1U << id)) == 0U)
                continue;
            const unsigned weight = s->state.workers[id].drunk_until_ms > s->state.elapsed_ms ? 2U : 1U;
            if (choice < weight) {
                (void)building_clock_balance_trigger(s, world, id, BUILDING_CLOCK_BALANCE_STUMBLE);
                break;
            }
            choice -= weight;
        }
    }
    events->next_start_ms = s->state.elapsed_ms + (count != 0U ? varied_interval(s, s->incident_policy.balance_interval_ms) : 1000U);
}

/* A due accident may need a worker to visit a real elevated ledge first.
 * This is an ordinary, preemptible inspection job using existing navigation;
 * it neither teleports the worker nor promises a fall through unsafe geometry. */
static void cleanup_ledge_inspection(building_clock_simulation_t* s, const building_clock_world_t* world) {
    if (s->accident_inspection_job_id >= BUILDING_CLOCK_MAX_JOBS)
        return;
    building_clock_job_t* job = &s->state.jobs[s->accident_inspection_job_id];
    if (job->kind != BUILDING_CLOCK_JOB_INSPECT || job->priority != 1U || job->target_node_id != s->accident_inspection_node_id) {
        s->accident_inspection_job_id = BUILDING_CLOCK_INVALID_ID;
        return;
    }
    const bool unsafe = job->target_node_id >= world->navigation.node_count ||
                        (job->reserved_worker_id < s->state.worker_count && !building_clock_incident_path_safe(s, world, job->reserved_worker_id, s->state.workers[job->reserved_worker_id].position,
                                                                                                               world->navigation.nodes[job->target_node_id].position));
    if ((s->accident_interval_ms == 0U || unsafe) && (job->status == BUILDING_CLOCK_JOB_PENDING || job->status == BUILDING_CLOCK_JOB_ACTIVE)) {
        if (job->reserved_worker_id < s->state.worker_count && s->state.workers[job->reserved_worker_id].reserved_edge_id != BUILDING_CLOCK_INVALID_EDGE_ID)
            s->state.workers[job->reserved_worker_id].recovery_recalled = true;
        else
            (void)building_clock_simulation_cancel_job(s, world, s->accident_inspection_job_id);
    }
    if (job->status == BUILDING_CLOCK_JOB_COMPLETE || job->status == BUILDING_CLOCK_JOB_CANCELLED || job->status == BUILDING_CLOCK_JOB_UNUSED) {
        (void)building_clock_simulation_recycle_job(s, s->accident_inspection_job_id);
        s->accident_inspection_job_id = BUILDING_CLOCK_INVALID_ID;
    }
}

static void stage_ledge_inspection(building_clock_simulation_t* s, const building_clock_world_t* world) {
    if (s->accident_inspection_job_id < BUILDING_CLOCK_MAX_JOBS) {
        const building_clock_job_t* job = &s->state.jobs[s->accident_inspection_job_id];
        if (job->kind == BUILDING_CLOCK_JOB_INSPECT && job->priority == 1U && job->target_node_id == s->accident_inspection_node_id &&
            (job->status == BUILDING_CLOCK_JOB_PENDING || job->status == BUILDING_CLOCK_JOB_ACTIVE))
            return;
        s->accident_inspection_job_id = BUILDING_CLOCK_INVALID_ID;
    }
    uint8_t best_node = BUILDING_CLOCK_INVALID_ID;
    int best_distance = INT32_MAX;
    for (unsigned worker = 0U; worker < s->state.worker_count; worker++) {
        if (building_clock_retaliation_claims_worker(s, (uint8_t)worker) || !free_worker(s, (uint8_t)worker))
            continue;
        const building_clock_worker_t* w = &s->state.workers[worker];
        for (unsigned node = 0U; node < world->navigation.node_count; node++) {
            const building_clock_point_t point = world->navigation.nodes[node].position;
            int distance = abs(point.x - w->position.x) + abs(point.y - w->position.y);
            if (distance >= best_distance || !building_clock_incident_path_safe(s, world, (uint8_t)worker, point, point))
                continue;
            bool usable = false;
            for (unsigned platform = 0U; platform < world->platform_count; platform++) {
                const building_clock_platform_t* floor = &world->platforms[platform];
                if (point.y != floor->surface_y || point.x < floor->x_start || point.x > floor->x_end)
                    continue;
                for (int direction = -1; direction <= 1; direction += 2) {
                    const int edge = direction < 0 ? floor->x_start : floor->x_end;
                    const int x = edge + direction * 8;
                    if (abs(edge - point.x) > 24 || x < 12 || x >= BUILDING_CLOCK_WORLD_WIDTH - 12)
                        continue;
                    int landing = world->date_band.y;
                    for (unsigned below = 0U; below < world->platform_count; below++) {
                        const building_clock_platform_t* lower = &world->platforms[below];
                        if (lower->surface_y > point.y && lower->surface_y < landing && x >= lower->x_start + 3 && x <= lower->x_end - 3)
                            landing = lower->surface_y;
                    }
                    usable |= landing < world->date_band.y && landing - point.y >= 48 && safe_column(world, x, point.y, landing) &&
                              building_clock_incident_path_safe(s, world, (uint8_t)worker, point, (building_clock_point_t){(int16_t)x, (int16_t)landing});
                }
            }
            if (!usable)
                continue;
            building_clock_route_t route;
            const building_clock_route_request_t request = {.start_node_id = w->current_node_id, .destination_node_id = (uint8_t)node};
            if (building_clock_find_route(world, &s->navigation, &request, &route) != BUILDING_CLOCK_ROUTE_OK)
                continue;
            bool safe = true;
            for (unsigned edge = 0U; edge < route.edge_count; edge++)
                safe &=
                    building_clock_incident_path_safe(s, world, (uint8_t)worker, world->navigation.nodes[route.node_ids[edge]].position, world->navigation.nodes[route.node_ids[edge + 1U]].position);
            if (safe) {
                best_node = (uint8_t)node;
                best_distance = distance;
            }
        }
    }
    if (best_node == BUILDING_CLOCK_INVALID_ID)
        return;
    s->accident_inspection_node_id = best_node;
    const building_clock_simple_job_spec_t spec = {.kind = BUILDING_CLOCK_JOB_INSPECT, .priority = 1U, .target_node_id = best_node, .action_duration_ms = 800U};
    (void)building_clock_simulation_add_job(s, world, &spec, &s->accident_inspection_job_id);
}

static void automatic_accident(building_clock_simulation_t* s, const building_clock_world_t* world, uint32_t delta) {
    /* One shared aftermath slot: an accepted confrontation gets first use.
     * Keep the accident opportunity due instead of killing a third worker
     * during recovery and cancelling the interaction just accepted. */
    if (!s->state.clock_initialized || s->state.retaliation.phase != BUILDING_CLOCK_RETALIATION_IDLE)
        return;
    building_clock_accident_t* a = &s->state.accident;
    bool drunken_opportunity = false;
    for (uint8_t id = 0U; id < s->state.worker_count; id++)
        drunken_opportunity |= s->state.workers[id].drunk_until_ms > s->state.elapsed_ms && free_worker(s, id);
    if (!drunken_opportunity && s->state.elapsed_ms < a->next_start_ms)
        return;
    uint16_t eligible = 0U;
    unsigned count = 0U, drunk = 0U;
    for (uint8_t id = 0U; id < s->state.worker_count; id++) {
        if (trigger_worker(s, world, BUILDING_CLOCK_AFTERLIFE_AUTO, id, true, false)) {
            eligible |= (uint16_t)(1U << id);
            count++;
            drunk += s->state.workers[id].drunk_until_ms > s->state.elapsed_ms ? 1U : 0U;
        }
    }
    /* A sober opportunity has weight one, a drunken one two. Advance the
     * existing rare-event clock by total exposure, then choose by those same
     * weights: each applicable drunk worker gets twice the sober risk, without
     * adding an unsafe per-frame fall or changing the configured base rate. */
    advance_exposure(&a->next_start_ms, &a->risk_fraction, s->state.elapsed_ms, delta, count, drunk);
    if (s->state.elapsed_ms < a->next_start_ms)
        return;
    if (count != 0U) {
        uint32_t choice = building_clock_random_bounded(&s->accident_random, count + drunk);
        for (uint8_t id = 0U; id < s->state.worker_count; id++) {
            if ((eligible & (uint16_t)(1U << id)) == 0U)
                continue;
            const uint32_t weight = s->state.workers[id].drunk_until_ms > s->state.elapsed_ms ? 2U : 1U;
            if (choice < weight) {
                (void)trigger_worker(s, world, BUILDING_CLOCK_AFTERLIFE_AUTO, id, false, false);
                return;
            }
            choice -= weight;
        }
    }
    stage_ledge_inspection(s, world);
    a->next_start_ms = s->state.elapsed_ms + 1000U;
}

bool building_clock_accident_particle(const building_clock_accident_t* a, unsigned index, uint32_t age, building_clock_point_t* p) {
    static const int16_t vx[BUILDING_CLOCK_ACCIDENT_PARTICLES] = {-48, -35, -22, -10, 0, 12, 25, 39, 48, -43, -29, -15, 8, 20, 32, 44};
    static const int16_t vy[BUILDING_CLOCK_ACCIDENT_PARTICLES] = {135, 158, 177, 188, 190, 181, 167, 142, 128, 148, 172, 185, 188, 175, 155, 136};
    if (a == NULL || p == NULL || a->cause != BUILDING_CLOCK_DEATH_FALL || index >= BUILDING_CLOCK_ACCIDENT_PARTICLES)
        return false;
    const uint32_t delay = index < 4U ? 0U : ((a->seed >> (index % 24U)) & 3U) * 30U;
    if (age < delay)
        return false;
    const uint32_t t = age - delay;
    const uint32_t landing = (uint32_t)vy[index] * 4U;
    if (t > landing + 120U)
        return false;
    const uint32_t flight = t < landing ? t : landing;
    int landing_dx = (int)vx[index] * (int)landing / 1000;
    if (a->impact.x + landing_dx < a->impact_left + 1)
        landing_dx = a->impact_left + 1 - a->impact.x;
    if (a->impact.x + landing_dx > a->impact_right - 1)
        landing_dx = a->impact_right - 1 - a->impact.x;
    p->x = (int16_t)(a->impact.x + landing_dx * (int)flight / (int)landing);
    p->y = (int16_t)(a->impact.y + (-(int64_t)vy[index] * flight * 1000 + (int64_t)250 * flight * flight) / 1000000);
    return true;
}

bool building_clock_accident_departure(const building_clock_accident_t* a, uint32_t age, building_clock_point_t* p) {
    if (a == NULL || p == NULL || age < DEPARTURE_DELAY_MS || age > DEPARTURE_DELAY_MS + 20000U)
        return false;
    const uint32_t t = age - DEPARTURE_DELAY_MS;
    const int displacement = (int)(t * 28U / 1000U);
    p->x = (int16_t)(a->impact.x + ((int)(t / 180U) % 8 < 4 ? 1 : -1) * 2);
    p->y = (int16_t)(a->impact.y + (a->heaven ? -displacement : displacement));
    return p->y >= -24 && p->y <= BUILDING_CLOCK_WORLD_HEIGHT + 24;
}

static bool safe_entry(const building_clock_simulation_t* s, const building_clock_world_t* world, building_clock_point_t p) {
    /* An entry must also remain safe if a digit hazard starts mid-arrival. */
    for (uint8_t id = 0U; id < BUILDING_CLOCK_DIGIT_COUNT; id++) {
        const building_clock_rect_t r = world->digit_work_areas[id].hazard_area;
        if (p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height)
            return false;
    }
    for (uint8_t id = 0U; id < s->state.hazard_count; id++) {
        const building_clock_rect_t r = s->state.hazards[id].area;
        if (p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height)
            return false;
    }
    return true;
}

static void enter_replacement(building_clock_simulation_t* s, const building_clock_world_t* world, uint32_t delta) {
    building_clock_accident_t* a = &s->state.accident;
    building_clock_worker_t* w = &s->state.workers[a->worker_id];
    if (w->presence == BUILDING_CLOCK_WORKER_ABSENT) {
        uint8_t best = BUILDING_CLOCK_INVALID_ID;
        int distance = 49;
        for (uint8_t node = 0U; node < world->navigation.node_count; node++) {
            const building_clock_point_t p = world->navigation.nodes[node].position;
            const int edge_distance = p.x < BUILDING_CLOCK_WORLD_WIDTH / 2 ? p.x : BUILDING_CLOCK_WORLD_WIDTH - p.x;
            bool endpoint = false;
            for (uint8_t platform = 0U; platform < world->platform_count; platform++) {
                const building_clock_platform_t* floor = &world->platforms[platform];
                endpoint |= p.y == floor->surface_y && (p.x == floor->x_start || p.x == floor->x_end);
            }
            if (endpoint && edge_distance < distance && safe_entry(s, world, p) && s->navigation.node_owner_masks[node] == 0U) {
                building_clock_route_t route;
                const building_clock_route_request_t request = {.start_node_id = node, .destination_node_id = world->worker_spawns[a->worker_id % world->worker_spawn_count].nav_node_id};
                if (building_clock_find_route(world, &s->navigation, &request, &route) != BUILDING_CLOCK_ROUTE_OK)
                    continue;
                best = node;
                distance = edge_distance;
            }
        }
        if (best == BUILDING_CLOCK_INVALID_ID || building_clock_navigation_reserve_node(world, &s->navigation, best, a->worker_id) != BUILDING_CLOCK_RESERVATION_ACQUIRED)
            return;
        a->entry = world->navigation.nodes[best].position;
        a->entry_node_id = best;
        a->entry_elapsed_ms = 0U;
        w->presence = BUILDING_CLOCK_WORKER_ENTERING;
        w->incarnation++;
        w->drunk_until_ms = 0U;
        w->current_node_id = best;
        w->behavior_timer_ms = w->state_elapsed_ms = 0U;
        w->state = BUILDING_CLOCK_WORKER_WALK;
    }
    a->entry_elapsed_ms += delta;
    const uint32_t t = a->entry_elapsed_ms < BUILDING_CLOCK_ACCIDENT_ENTRY_MS ? a->entry_elapsed_ms : BUILDING_CLOCK_ACCIDENT_ENTRY_MS;
    const int start = a->entry.x < BUILDING_CLOCK_WORLD_WIDTH / 2 ? -14 : BUILDING_CLOCK_WORLD_WIDTH + 14;
    w->position.x = (int16_t)(start + (a->entry.x - start) * (int)t / (int)BUILDING_CLOCK_ACCIDENT_ENTRY_MS);
    w->position.y = (int16_t)(a->entry.y - (int64_t)4 * 7 * t * (BUILDING_CLOCK_ACCIDENT_ENTRY_MS - t) / (BUILDING_CLOCK_ACCIDENT_ENTRY_MS * BUILDING_CLOCK_ACCIDENT_ENTRY_MS));
    w->facing = start < a->entry.x ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
    if (t == BUILDING_CLOCK_ACCIDENT_ENTRY_MS) {
        w->presence = BUILDING_CLOCK_WORKER_PRESENT;
        w->state = BUILDING_CLOCK_WORKER_IDLE;
        /* Once on site, return through ordinary navigation to this roster
         * slot's generated station. Construction may recall the newcomer. */
        if (!building_clock_simulation_transition_active(s)) {
            building_clock_route_t route;
            const uint8_t destination = world->worker_spawns[a->worker_id % world->worker_spawn_count].nav_node_id;
            const building_clock_route_request_t request = {.start_node_id = w->current_node_id, .destination_node_id = destination};
            if (building_clock_find_route(world, &s->navigation, &request, &route) == BUILDING_CLOCK_ROUTE_OK && route.edge_count != 0U) {
                w->route_purpose = BUILDING_CLOCK_WORKER_ROUTE_SITE_ENTRY;
                w->destination_node_id = destination;
                w->route_node_count = route.node_count;
                w->route_edge_count = route.edge_count;
                w->route_node_index = 0U;
                memcpy(w->route_node_ids, route.node_ids, route.node_count);
                for (uint8_t edge = 0U; edge < route.edge_count; edge++)
                    w->route_edge_ids[edge] = (uint8_t)route.edge_ids[edge];
                w->state = BUILDING_CLOCK_WORKER_CHOOSE_JOB;
            }
        }
        a->replacement_joined = true;
        a->replacements++;
    }
}

void building_clock_accidents_step(building_clock_simulation_t* s, const building_clock_world_t* world, uint32_t delta) {
    cleanup_ledge_inspection(s, world);
    automatic_balance(s, world, delta);
    building_clock_accident_t* a = &s->state.accident;
    if (a->phase == BUILDING_CLOCK_ACCIDENT_IDLE) {
        if (s->accident_interval_ms != 0U)
            automatic_accident(s, world, delta);
        return;
    }
    building_clock_worker_t* w = &s->state.workers[a->worker_id];
    a->elapsed_ms += delta;
    const uint32_t fall_start = a->approach_ms + BUILDING_CLOCK_ACCIDENT_STUMBLE_MS;
    if (a->phase < BUILDING_CLOCK_ACCIDENT_FALL && !building_clock_incident_path_safe(s, world, a->worker_id, w->position, a->impact)) {
        const building_clock_reservation_status_t reserved = building_clock_navigation_reserve_node(world, &s->navigation, w->current_node_id, a->worker_id);
        if (reserved != BUILDING_CLOCK_RESERVATION_ACQUIRED && reserved != BUILDING_CLOCK_RESERVATION_ALREADY_HELD)
            return;
        w->presence = BUILDING_CLOCK_WORKER_PRESENT;
        w->platform_activity_phase = BUILDING_CLOCK_PLATFORM_RETURN;
        w->state = BUILDING_CLOCK_WORKER_WALK;
        a->aborted++;
        a->phase = BUILDING_CLOCK_ACCIDENT_IDLE;
        a->next_start_ms = s->state.elapsed_ms + next_interval(s);
        return;
    }
    if (a->phase != BUILDING_CLOCK_ACCIDENT_AFTERMATH && a->elapsed_ms < a->approach_ms) {
        w->position.x = (int16_t)(a->start.x + (a->ledge.x - a->start.x) * (int)a->elapsed_ms / (int)a->approach_ms);
        w->state = BUILDING_CLOCK_WORKER_WALK;
    } else if (a->phase != BUILDING_CLOCK_ACCIDENT_AFTERMATH && a->elapsed_ms < fall_start) {
        a->phase = BUILDING_CLOCK_ACCIDENT_STUMBLE;
        w->position = a->ledge;
        w->state = BUILDING_CLOCK_WORKER_WATCH;
    } else if (a->phase != BUILDING_CLOCK_ACCIDENT_AFTERMATH && a->elapsed_ms < a->impact_ms) {
        a->phase = BUILDING_CLOCK_ACCIDENT_FALL;
        w->position = building_clock_accident_fall_position(a, a->elapsed_ms - fall_start);
    } else {
        if (a->phase != BUILDING_CLOCK_ACCIDENT_AFTERMATH) {
            a->phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH;
            a->deaths++;
            w->presence = BUILDING_CLOCK_WORKER_ABSENT;
            w->position = a->impact;
            w->state = BUILDING_CLOCK_WORKER_WAIT;
        }
        const uint32_t age = a->elapsed_ms - a->impact_ms;
        if (!a->replacement_joined && age >= REPLACEMENT_DELAY_MS)
            enter_replacement(s, world, delta);
        building_clock_point_t departure;
        if (a->replacement_joined && age > DEPARTURE_DELAY_MS && !building_clock_accident_departure(a, age, &departure)) {
            a->phase = BUILDING_CLOCK_ACCIDENT_IDLE;
            a->next_start_ms = s->state.elapsed_ms + next_interval(s);
        }
    }
}
