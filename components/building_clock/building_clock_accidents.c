#include "building_clock_accidents.h"

#include <stdlib.h>
#include <string.h>

#include "building_clock_upkeep.h"

#define REPLACEMENT_DELAY_MS 1400U
#define DEPARTURE_DELAY_MS 900U

static uint32_t next_interval(building_clock_simulation_t* s) {
    const uint32_t interval = s->accident_interval_ms;
    const uint32_t variation = interval / 5U;
    /* Saturation bounds configuration arithmetic, not the simulation clock. */
    const uint32_t safe = interval > UINT32_MAX - variation - 1U ? UINT32_MAX - variation - 1U : interval;
    return building_clock_random_range(&s->accident_random, safe - variation, safe + variation + 1U);
}

void building_clock_accidents_init(building_clock_simulation_t* s, const building_clock_world_t* world) {
    building_clock_random_init(&s->accident_random, building_clock_random_derive_seed(world->replay.root_seed, BUILDING_CLOCK_RANDOM_ACCIDENTS));
    s->accident_interval_ms = 900000U;
    s->state.accident.worker_id = BUILDING_CLOCK_INVALID_ID;
    s->state.accident.entry_node_id = BUILDING_CLOCK_INVALID_ID;
    s->state.accident.next_start_ms = s->state.elapsed_ms + next_interval(s);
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

static bool critical_work(const building_clock_simulation_t* s) {
    if (building_clock_simulation_transition_active(s) || s->state.hazard_count != 0U)
        return true;
    for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
        const building_clock_job_t* j = &s->state.jobs[job];
        if (j->status != BUILDING_CLOCK_JOB_UNUSED && j->status != BUILDING_CLOCK_JOB_COMPLETE && j->status != BUILDING_CLOCK_JOB_CANCELLED && j->priority > 1U)
            return true;
    }
    return false;
}

static bool free_worker(const building_clock_simulation_t* s, uint8_t id) {
    const building_clock_worker_t* w = &s->state.workers[id];
    if (w->presence != BUILDING_CLOCK_WORKER_PRESENT || w->current_job_id != BUILDING_CLOCK_INVALID_ID || w->carried_load_id != BUILDING_CLOCK_INVALID_ID ||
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

building_clock_point_t building_clock_accident_fall_position(const building_clock_accident_t* a, uint32_t elapsed_ms) {
    const uint32_t t = elapsed_ms < a->fall_ms ? elapsed_ms : a->fall_ms;
    const uint32_t drift = t < 180U ? t : 180U;
    building_clock_point_t p = {(int16_t)(a->ledge.x + a->direction * 8 * (int)drift / 180), (int16_t)(a->ledge.y + (int64_t)320 * t * t / 1000000)};
    if (elapsed_ms >= a->fall_ms)
        p = a->impact;
    return p;
}

static bool trigger_worker(building_clock_simulation_t* s, const building_clock_world_t* world, building_clock_afterlife_t fate, uint8_t selected, bool probe) {
    if (s == NULL || world == NULL || fate > BUILDING_CLOCK_AFTERLIFE_HELL || s->state.accident.phase != BUILDING_CLOCK_ACCIDENT_IDLE || critical_work(s))
        return false;
    for (uint8_t worker = 0U; worker < s->state.worker_count; worker++) {
        if (selected != BUILDING_CLOCK_INVALID_ID && worker != selected)
            continue;
        if (!free_worker(s, worker))
            continue;
        building_clock_worker_t* w = &s->state.workers[worker];
        for (uint8_t platform = 0U; platform < world->platform_count; platform++) {
            const building_clock_platform_t* p = &world->platforms[platform];
            if (w->position.y != p->surface_y || w->position.x < p->x_start || w->position.x > p->x_end)
                continue;
            for (int direction = -1; direction <= 1; direction += 2) {
                const int edge = direction < 0 ? p->x_start : p->x_end;
                const int x = edge + direction * 8;
                if (abs(edge - w->position.x) > 96 || x < 12 || x >= BUILDING_CLOCK_WORLD_WIDTH - 12)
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
    return trigger_worker(s, world, fate, BUILDING_CLOCK_INVALID_ID, false);
}

static void automatic_accident(building_clock_simulation_t* s, const building_clock_world_t* world, uint32_t delta) {
    building_clock_accident_t* a = &s->state.accident;
    bool drunken_opportunity = false;
    for (uint8_t id = 0U; id < s->state.worker_count; id++)
        drunken_opportunity |= s->state.workers[id].drunk_until_ms > s->state.elapsed_ms && free_worker(s, id);
    if (!drunken_opportunity && s->state.elapsed_ms < a->next_start_ms)
        return;
    if (critical_work(s)) {
        if (s->state.elapsed_ms >= a->next_start_ms)
            a->next_start_ms = s->state.elapsed_ms + 1000U;
        return;
    }
    uint16_t eligible = 0U;
    unsigned count = 0U, drunk = 0U;
    for (uint8_t id = 0U; id < s->state.worker_count; id++) {
        if (trigger_worker(s, world, BUILDING_CLOCK_AFTERLIFE_AUTO, id, true)) {
            eligible |= (uint16_t)(1U << id);
            count++;
            drunk += s->state.workers[id].drunk_until_ms > s->state.elapsed_ms ? 1U : 0U;
        }
    }
    /* A sober opportunity has weight one, a drunken one two. Advance the
     * existing rare-event clock by total exposure, then choose by those same
     * weights: each applicable drunk worker gets twice the sober risk, without
     * adding an unsafe per-frame fall or changing the configured base rate. */
    if (count != 0U && drunk != 0U && a->next_start_ms > s->state.elapsed_ms) {
        const uint64_t extra = a->risk_fraction + (uint64_t)delta * drunk * 65536U / count;
        a->risk_fraction = (uint16_t)(extra % 65536U);
        const uint64_t credit = extra / 65536U, left = a->next_start_ms - s->state.elapsed_ms;
        a->next_start_ms -= credit < left ? credit : left;
    }
    if (s->state.elapsed_ms < a->next_start_ms)
        return;
    if (count != 0U) {
        uint32_t choice = building_clock_random_bounded(&s->accident_random, count + drunk);
        for (uint8_t id = 0U; id < s->state.worker_count; id++) {
            if ((eligible & (uint16_t)(1U << id)) == 0U)
                continue;
            const uint32_t weight = s->state.workers[id].drunk_until_ms > s->state.elapsed_ms ? 2U : 1U;
            if (choice < weight) {
                (void)trigger_worker(s, world, BUILDING_CLOCK_AFTERLIFE_AUTO, id, false);
                return;
            }
            choice -= weight;
        }
    }
    a->next_start_ms = s->state.elapsed_ms + 1000U;
}

bool building_clock_accident_particle(const building_clock_accident_t* a, unsigned index, uint32_t age, building_clock_point_t* p) {
    static const int16_t vx[BUILDING_CLOCK_ACCIDENT_PARTICLES] = {-48, -35, -22, -10, 0, 12, 25, 39, 48, -43, -29, -15, 8, 20, 32, 44};
    static const int16_t vy[BUILDING_CLOCK_ACCIDENT_PARTICLES] = {135, 158, 177, 188, 190, 181, 167, 142, 128, 148, 172, 185, 188, 175, 155, 136};
    if (a == NULL || p == NULL || index >= BUILDING_CLOCK_ACCIDENT_PARTICLES)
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
    building_clock_accident_t* a = &s->state.accident;
    if (a->phase == BUILDING_CLOCK_ACCIDENT_IDLE) {
        if (s->accident_interval_ms != 0U)
            automatic_accident(s, world, delta);
        return;
    }
    building_clock_worker_t* w = &s->state.workers[a->worker_id];
    a->elapsed_ms += delta;
    const uint32_t fall_start = a->approach_ms + BUILDING_CLOCK_ACCIDENT_STUMBLE_MS;
    if (a->phase < BUILDING_CLOCK_ACCIDENT_FALL && critical_work(s)) {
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
    if (a->elapsed_ms < a->approach_ms) {
        w->position.x = (int16_t)(a->start.x + (a->ledge.x - a->start.x) * (int)a->elapsed_ms / (int)a->approach_ms);
        w->state = BUILDING_CLOCK_WORKER_WALK;
    } else if (a->elapsed_ms < fall_start) {
        a->phase = BUILDING_CLOCK_ACCIDENT_STUMBLE;
        w->position = a->ledge;
        w->state = BUILDING_CLOCK_WORKER_WATCH;
    } else if (a->elapsed_ms < a->impact_ms) {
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
