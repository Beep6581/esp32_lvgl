#include "building_clock_accidents.h"
#include "building_clock_generator.h"
#include "building_clock_scene.h"
#include "building_clock_world_selection.h"

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef NDEBUG
#error "Accident tests require assertions"
#endif

static building_clock_world_t world;
static building_clock_simulation_t simulation, replay, initial;

static bool on_platform(building_clock_point_t point) {
    for (uint8_t id = 0U; id < world.platform_count; id++) {
        const building_clock_platform_t* p = &world.platforms[id];
        if (point.y == p->surface_y && point.x >= p->x_start && point.x <= p->x_end)
            return true;
    }
    return false;
}

static bool fixture(uint64_t seed, building_clock_afterlife_t fate) {
    const building_clock_world_selection_result_t selected = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_accidents_set_interval(&simulation, 0U));
    building_clock_incident_policy_t policy = simulation.incident_policy;
    policy.balance_interval_ms = 0U;
    policy.bottle_collisions = false;
    policy.retaliation_per_mille = 0U;
    assert(building_clock_incidents_set_policy(&simulation, &policy)); /* Explicit-fall fixtures; continuous tests enable all incidents. */
    for (uint8_t node = 0U; node < world.navigation.node_count; node++) {
        if (!on_platform(world.navigation.nodes[node].position))
            continue;
        building_clock_navigation_release_owner(&simulation.navigation, 0U);
        simulation.state.workers[0].position = world.navigation.nodes[node].position;
        simulation.state.workers[0].current_node_id = node;
        initial = simulation;
        if (building_clock_accidents_trigger(&simulation, &world, fate)) {
            replay = simulation;
            return true;
        }
    }
    assert(memcmp(&simulation, &initial, sizeof(simulation)) == 0);
    printf("No safe fall seed=%016" PRIx64 " family=%u: no geometry invented\n", seed, world.topology_family);
    return false;
}

static void no_owner(uint8_t worker) {
    const uint16_t mask = (uint16_t)(1U << worker);
    for (uint8_t node = 0U; node < world.navigation.node_count; node++)
        assert((simulation.navigation.node_owner_masks[node] & mask) == 0U);
    for (uint16_t edge = 0U; edge < world.navigation.edge_count; edge++)
        assert((simulation.navigation.edge_owner_masks[edge] & mask) == 0U);
    for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
        const building_clock_job_t* j = &simulation.state.jobs[job];
        if (j->status == BUILDING_CLOCK_JOB_ACTIVE || j->status == BUILDING_CLOCK_JOB_RESERVED)
            assert(j->reserved_worker_id != worker);
    }
}

static void particle_tests(void) {
    const building_clock_accident_t a = {.impact = {240, 350}, .impact_left = 10, .impact_right = 470, .fall_ms = 1000U, .ledge = {240, 30}, .direction = 1};
    int highest = 0;
    for (unsigned index = 0U; index < BUILDING_CLOCK_ACCIDENT_PARTICLES; index++) {
        for (uint32_t ms = 0U; ms <= 1100U; ms += 10U) {
            building_clock_point_t p;
            if (building_clock_accident_particle(&a, index, ms, &p)) {
                assert(p.y <= a.impact.y && p.x >= a.impact_left && p.x <= a.impact_right);
                if (a.impact.y - p.y > highest)
                    highest = a.impact.y - p.y;
            }
        }
        building_clock_point_t p;
        assert(!building_clock_accident_particle(&a, index, 1100U, &p));
    }
    assert(highest >= (int)BUILDING_CLOCK_ACCIDENT_BODY_HEIGHT * 2 - 1 && highest <= (int)BUILDING_CLOCK_ACCIDENT_BODY_HEIGHT * 2 + 1);
    building_clock_point_t p50, p150, p250, p350, p450, p550;
    assert(building_clock_accident_particle(&a, 4U, 50U, &p50));
    assert(building_clock_accident_particle(&a, 4U, 150U, &p150));
    assert(building_clock_accident_particle(&a, 4U, 250U, &p250));
    assert(building_clock_accident_particle(&a, 4U, 350U, &p350));
    assert(building_clock_accident_particle(&a, 4U, 450U, &p450));
    assert(building_clock_accident_particle(&a, 4U, 550U, &p550));
    assert(p150.y - p50.y < p250.y - p150.y && p250.y - p150.y < p350.y - p250.y);
    assert(p550.y - p450.y > p450.y - p350.y);
    const building_clock_point_t f100 = building_clock_accident_fall_position(&a, 100U), f200 = building_clock_accident_fall_position(&a, 200U), f300 = building_clock_accident_fall_position(&a, 300U);
    assert(f300.y - f200.y > f200.y - f100.y && f200.y - f100.y > f100.y - a.ledge.y);
    printf("Splash: %u particles, maximum rise=%d for body height=%u; ballistic acceleration verified\n", BUILDING_CLOCK_ACCIDENT_PARTICLES, highest, BUILDING_CLOCK_ACCIDENT_BODY_HEIGHT);
}

static void refusal_and_cleanup(void) {
    assert(fixture(UINT64_C(0x6a09e667f3bcc909), BUILDING_CLOCK_AFTERLIFE_AUTO));
    const building_clock_simulation_t active = simulation;
    assert(!building_clock_accidents_trigger(&simulation, &world, BUILDING_CLOCK_AFTERLIFE_AUTO));
    assert(memcmp(&simulation, &active, sizeof(simulation)) == 0);
    const uint8_t victim = simulation.state.accident.worker_id;
    simulation = initial;
    for (uint8_t worker = 0U; worker < simulation.state.worker_count; worker++)
        simulation.state.workers[worker].carried_load_id = 0U;
    const building_clock_simulation_t carrying = simulation;
    assert(!building_clock_accidents_trigger(&simulation, &world, BUILDING_CLOCK_AFTERLIFE_AUTO));
    assert(memcmp(&simulation, &carrying, sizeof(simulation)) == 0);
    for (unsigned kind = 0U; kind < 6U; kind++) {
        simulation = initial;
        for (uint8_t worker = 0U; worker < simulation.state.worker_count; worker++)
            if (worker != victim)
                simulation.state.workers[worker].presence = BUILDING_CLOCK_WORKER_ABSENT;
        building_clock_worker_t* owner = &simulation.state.workers[victim];
        if (kind == 0U)
            owner->rope.phase = BUILDING_CLOCK_ROPE_WORK;
        else if (kind == 1U) {
            simulation.state.cranes[0].operator_worker_id = victim;
            simulation.state.crane_count = 1U;
        } else if (kind == 2U) {
            simulation.state.loads[0].status = BUILDING_CLOCK_LOAD_CARRIED;
            simulation.state.loads[0].carrier_worker_id = victim;
        } else if (kind == 3U) {
            simulation.state.debris[0].status = BUILDING_CLOCK_DEBRIS_RESERVED;
            simulation.state.debris[0].reserved_worker_id = victim;
        } else if (kind == 4U) {
            simulation.state.jobs[0].status = BUILDING_CLOCK_JOB_ACTIVE;
            simulation.state.jobs[0].reserved_worker_id = victim;
        } else {
            simulation.state.lifts[0].worker_occupancy_mask = (uint16_t)(1U << victim);
            simulation.state.lift_count = 1U;
        }
        const building_clock_simulation_t owned = simulation;
        assert(!building_clock_accidents_trigger(&simulation, &world, BUILDING_CLOCK_AFTERLIFE_AUTO));
        assert(memcmp(&simulation, &owned, sizeof(simulation)) == 0);
    }
    simulation = initial;
    assert(building_clock_simulation_set_time(&simulation, &world, 15U, 0U) == BUILDING_CLOCK_SIMULATION_OK);
    /* A real local hazard excludes the fall, not unrelated building work. */
    simulation.state.hazard_count = 1U;
    simulation.state.hazards[0].area = (building_clock_rect_t){0, 0, BUILDING_CLOCK_WORLD_WIDTH, BUILDING_CLOCK_WORLD_HEIGHT};
    const building_clock_simulation_t construction = simulation;
    assert(!building_clock_accidents_trigger(&simulation, &world, BUILDING_CLOCK_AFTERLIFE_AUTO));
    assert(memcmp(&simulation, &construction, sizeof(simulation)) == 0);

    simulation = initial;
    building_clock_worker_t* w = &simulation.state.workers[victim];
    for (uint8_t platform = 0U; platform < world.platform_count; platform++) {
        if (world.platforms[platform].surface_y != w->position.y || !simulation.state.upkeep[platform].enabled)
            continue;
        w->site_activity = BUILDING_CLOCK_UPKEEP_TIGHTEN;
        w->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
        w->site_station_id = platform;
        simulation.state.upkeep[platform].owner_worker_id = victim;
        break;
    }
    assert(building_clock_accidents_trigger(&simulation, &world, BUILDING_CLOCK_AFTERLIFE_AUTO));
    no_owner(simulation.state.accident.worker_id);
    for (uint8_t platform = 0U; platform < world.platform_count; platform++)
        assert(simulation.state.upkeep[platform].owner_worker_id != simulation.state.accident.worker_id);
    assert(!building_clock_accidents_set_interval(&simulation, UINT32_MAX));
}

static void batch(void) {
    unsigned families = 0U, departures = 0U, abortions = 0U, no_fall = 0U;
    uint32_t maximum_duration = 0U;
    for (unsigned root = 0U; root < 32U; root++) {
        const uint64_t seed = UINT64_C(0x6a09e667f3bcc909) + root * UINT64_C(0x9e3779b97f4a7c15);
        if (!fixture(seed, root % 2U == 0U ? BUILDING_CLOCK_AFTERLIFE_HEAVEN : BUILDING_CLOCK_AFTERLIFE_HELL)) {
            no_fall++;
            continue;
        }
        families |= 1U << world.topology_family;
        const uint8_t victim = simulation.state.accident.worker_id;
        bool entry_seen = false, impact_seen = false, changed = false;
        for (unsigned tick = 0U; tick < 600U && simulation.state.accident.phase != BUILDING_CLOCK_ACCIDENT_IDLE; tick++) {
            if (!changed && ((root % 3U == 0U && tick == 0U) || (root % 3U == 1U && simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_FALL))) {
                assert(building_clock_simulation_set_time(&simulation, &world, root % 2U == 0U ? 0U : 15U, 0U) == BUILDING_CLOCK_SIMULATION_OK);
                assert(building_clock_simulation_set_time(&replay, &world, root % 2U == 0U ? 0U : 15U, 0U) == BUILDING_CLOCK_SIMULATION_OK);
                if (root % 3U == 0U) {
                    simulation.state.preparation.active = replay.state.preparation.active = true;
                    simulation.state.preparation.positioned_worker_mask = replay.state.preparation.positioned_worker_mask = (uint16_t)(1U << victim);
                    building_clock_accidents_step(&simulation, &world, 0U);
                    building_clock_accidents_step(&replay, &world, 0U);
                }
                changed = true;
            }
            const building_clock_worker_t previous = simulation.state.workers[victim];
            assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
            assert(building_clock_simulation_step(&replay, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
            assert(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
            const building_clock_accident_t* a = &simulation.state.accident;
            const building_clock_worker_t* w = &simulation.state.workers[victim];
            if (w->presence == BUILDING_CLOCK_WORKER_ABSENT || w->presence == BUILDING_CLOCK_WORKER_ACCIDENT)
                no_owner(victim);
            if (w->presence == BUILDING_CLOCK_WORKER_ENTERING) {
                assert(w->current_job_id == BUILDING_CLOCK_INVALID_ID && w->carried_load_id == BUILDING_CLOCK_INVALID_ID);
                assert(a->entry_node_id < world.navigation.node_count);
                assert(abs(w->position.x - previous.position.x) < 10 || previous.presence == BUILDING_CLOCK_WORKER_ABSENT);
                entry_seen = true;
            }
            if (a->phase == BUILDING_CLOCK_ACCIDENT_AFTERMATH)
                impact_seen = true;
            building_clock_scene_snapshot_t snapshot;
            assert(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK);
            assert(memcmp(&snapshot.state.accident, a, sizeof(*a)) == 0);
        }
        const building_clock_accident_t* a = &simulation.state.accident;
        assert(a->phase == BUILDING_CLOCK_ACCIDENT_IDLE && simulation.state.workers[victim].presence == BUILDING_CLOCK_WORKER_PRESENT);
        if (root % 3U == 0U) {
            assert(a->aborted == 1U && a->deaths == 0U && !entry_seen);
            abortions++;
        } else {
            assert(a->deaths == 1U && a->replacements == 1U && impact_seen && entry_seen);
            assert(simulation.state.workers[victim].incarnation == 1U);
            departures++;
        }
        if (a->elapsed_ms > maximum_duration)
            maximum_duration = a->elapsed_ms;
        printf("Accident root=%u family=%u fate=%s fall=%u impact=%u duration=%u aborted=%u replacement=%u\n", root, world.topology_family, a->heaven ? "heaven" : "hell", a->fall_ms, a->impact_ms,
               a->elapsed_ms, a->aborted, a->replacements);
    }
    assert(families == 31U && departures + abortions >= 24U);
    printf("Accident batch: 32 roots families=%u departures=%u safe pre-fall abortions=%u no-safe-fall=%u max-duration=%u ms; replay exact\n", families, departures, abortions, no_fall,
           maximum_duration);
}

static void repeated_and_rollover(void) {
    assert(fixture(UINT64_C(0x6a09e667f3bcc909), BUILDING_CLOCK_AFTERLIFE_AUTO));
    assert(building_clock_accidents_set_interval(&simulation, 1000U));
    assert(simulation.state.accident.next_start_ms >= 800U && simulation.state.accident.next_start_ms <= 1200U);
    for (unsigned tick = 0U; tick < 3600U; tick++) {
        assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        if (simulation.state.accident.replacements >= 3U && simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE)
            break;
    }
    assert(simulation.state.accident.replacements >= 3U && simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE);
    printf("Repeated triggers: %u deaths and %u physical replacements; frequency configurable\n", simulation.state.accident.deaths, simulation.state.accident.replacements);

    assert(fixture(UINT64_C(0xf9fd2ded6d5b25c6), BUILDING_CLOCK_AFTERLIFE_HELL));
    while (simulation.state.accident.phase != BUILDING_CLOCK_ACCIDENT_FALL)
        assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, 0U, 0U) == BUILDING_CLOCK_SIMULATION_OK);
    unsigned ms = 0U;
    while (ms < 300000U && (building_clock_simulation_transition_active(&simulation) || simulation.state.accident.phase != BUILDING_CLOCK_ACCIDENT_IDLE)) {
        assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        ms += 50U;
    }
    assert(!building_clock_simulation_transition_active(&simulation) && simulation.state.accident.deaths == 1U && simulation.state.accident.replacements == 1U);
    for (uint8_t worker = 0U; worker < simulation.state.worker_count; worker++)
        assert(simulation.state.workers[worker].presence == BUILDING_CLOCK_WORKER_PRESENT);
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        assert(simulation.state.digits[digit].current_digit == 0U);
        for (uint8_t section = 0U; section < simulation.state.digits[digit].outgoing.section_count; section++)
            assert(simulation.state.digits[digit].outgoing.sections[section].assigned_job_id == BUILDING_CLOCK_INVALID_ID);
    }
    printf("Midnight during fall: all four digits stable after %u ms, replacement contributing, no section-job references\n", ms);
}

static void exact_impact_and_fates(void) {
    assert(fixture(UINT64_C(0x6a09e667f3bcc909), BUILDING_CLOCK_AFTERLIFE_HEAVEN));
    uint32_t remaining = simulation.state.accident.impact_ms - 1U;
    while (remaining > 0U) {
        const uint32_t delta = remaining < 1000U ? remaining : 1000U;
        assert(building_clock_simulation_step(&simulation, &world, delta).status == BUILDING_CLOCK_SIMULATION_OK);
        remaining -= delta;
    }
    const uint8_t worker = simulation.state.accident.worker_id;
    assert(simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_FALL && simulation.state.accident.deaths == 0U);
    assert(simulation.state.workers[worker].position.y < simulation.state.accident.impact.y);
    assert(building_clock_simulation_step(&simulation, &world, 1U).status == BUILDING_CLOCK_SIMULATION_OK);
    assert(simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_AFTERMATH && simulation.state.accident.deaths == 1U);
    assert(simulation.state.workers[worker].presence == BUILDING_CLOCK_WORKER_ABSENT);
    assert(simulation.state.accident.elapsed_ms == simulation.state.accident.impact_ms);
    building_clock_point_t point;
    assert(!building_clock_accident_departure(&simulation.state.accident, UINT32_MAX, &point));
    unsigned fates = 0U;
    for (unsigned root = 0U; root < 8U; root++) {
        assert(fixture(UINT64_C(0x6a09e667f3bcc909) + root * UINT64_C(0x9e3779b97f4a7c15), BUILDING_CLOCK_AFTERLIFE_AUTO));
        fates |= 1U << simulation.state.accident.heaven;
    }
    assert(fates == 3U);
    puts("Impact switches body to splash at the exact millisecond; automatic fates cover heaven and hell");
}

static void drunken_risk(void) {
    assert(fixture(UINT64_C(0x6a09e667f3bcc909), BUILDING_CLOCK_AFTERLIFE_HEAVEN));
    building_clock_simulation_t base = initial;
    base.state.workers[0] = initial.state.workers[simulation.state.accident.worker_id];
    base.state.worker_count = 2U;
    base.state.workers[1] = base.state.workers[0];
    base.accident_interval_ms = 900000U;
    base.state.accident.next_start_ms = 100000U;
    base.state.elapsed_ms = 1000U;
    for (unsigned drunk = 0U; drunk <= 2U; drunk++) {
        simulation = base;
        for (unsigned id = 0U; id < drunk; id++)
            simulation.state.workers[id].drunk_until_ms = 10000U;
        building_clock_accidents_step(&simulation, &world, 50U);
        assert(simulation.state.accident.next_start_ms == 100000U - 25U * drunk);
        assert(simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE);
    }
    unsigned chosen_drunk = 0U;
    for (unsigned seed = 0U; seed < 1000U; seed++) {
        simulation = base;
        simulation.state.workers[0].drunk_until_ms = 10000U;
        simulation.state.accident.next_start_ms = 0U;
        building_clock_random_init(&simulation.accident_random, seed);
        building_clock_random_t expected = simulation.accident_random;
        const uint8_t owner = building_clock_random_bounded(&expected, 3U) < 2U ? 0U : 1U;
        replay = simulation;
        building_clock_accidents_step(&simulation, &world, 50U);
        building_clock_accidents_step(&replay, &world, 50U);
        assert(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
        assert(simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_APPROACH);
        assert(simulation.state.accident.worker_id == owner);
        chosen_drunk += owner == 0U ? 1U : 0U;
    }
    simulation = base;
    simulation.state.workers[0].drunk_until_ms = 10000U;
    simulation.accident_interval_ms = 0U;
    building_clock_accidents_step(&simulation, &world, 50U);
    assert(simulation.state.accident.next_start_ms == base.state.accident.next_start_ms);
    printf("Drunken risk: exposure 1/1.5/2x for 0/1/2 of two eligible workers; 2:1 weighted selection %u/1000; disabled stays disabled\n", chosen_drunk);
    for (unsigned drunk = 0U; drunk < 2U; drunk++) {
        simulation = base;
        simulation.state.accident.next_start_ms = UINT64_MAX;
        simulation.state.workers[0].drunk_until_ms = drunk != 0U ? 10000U : 0U;
        const clock_t start = clock();
        for (unsigned tick = 0U; tick < 100000U; tick++)
            building_clock_accidents_step(&simulation, &world, 50U);
        printf("Automatic risk check host CPU (%s): %.3f us/update (two geometrically eligible workers, not ESP32 timing)\n", drunk != 0U ? "drunken" : "sober",
               (double)(clock() - start) * 1e6 / CLOCKS_PER_SEC / 100000.0);
    }
}

static void benchmark(void) {
    assert(fixture(UINT64_C(0x6a09e667f3bcc909), BUILDING_CLOCK_AFTERLIFE_HEAVEN));
    const building_clock_simulation_t active = simulation;
    uint32_t checksum = 0U;
    clock_t started = clock();
    for (unsigned frame = 0U; frame < 100000U; frame++) {
        for (unsigned id = 0U; id < BUILDING_CLOCK_ACCIDENT_PARTICLES; id++) {
            building_clock_point_t p;
            if (building_clock_accident_particle(&active.state.accident, id, frame % 1100U, &p))
                checksum += (uint32_t)(p.x + p.y);
        }
    }
    printf("Splash sampling host CPU: %.3f us per 16-particle frame, checksum=%u (default host build, not ESP32 timing)\n", (double)(clock() - started) * 1e6 / CLOCKS_PER_SEC / 100000.0, checksum);
    for (unsigned enabled = 0U; enabled < 2U; enabled++) {
        simulation = enabled != 0U ? active : initial;
        simulation.accident_interval_ms = 0U;
        started = clock();
        for (unsigned tick = 0U; tick < 100000U; tick++) {
            if (enabled != 0U && simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE)
                simulation = active;
            simulation.state.elapsed_ms += 50U;
            building_clock_accidents_step(&simulation, &world, 50U);
        }
        printf("Accident runtime host CPU (%s): %.3f us per 50-ms update (includes rare entry queries/reset copy)\n", enabled != 0U ? "active" : "disabled",
               (double)(clock() - started) * 1e6 / CLOCKS_PER_SEC / 100000.0);
    }
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0U);
    particle_tests();
    refusal_and_cleanup();
    batch();
    repeated_and_rollover();
    exact_impact_and_fates();
    drunken_risk();
    benchmark();
    printf("Sizes: worker=%zu accident=%zu state=%zu simulation=%zu snapshot=%zu; no particle state\n", sizeof(building_clock_worker_t), sizeof(building_clock_accident_t),
           sizeof(building_clock_simulation_state_t), sizeof(building_clock_simulation_t), sizeof(building_clock_scene_snapshot_t));
    return 0;
}
