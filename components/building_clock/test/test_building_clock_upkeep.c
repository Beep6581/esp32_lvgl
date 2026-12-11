#include "building_clock_accidents.h"
#include "building_clock_events.h"
#include "building_clock_generator.h"
#include "building_clock_geometry.h"
#include "building_clock_scene.h"
#include "building_clock_upkeep.h"
#include "building_clock_world_selection.h"

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef NDEBUG
#error "Upkeep tests require assertions"
#endif

static building_clock_world_t world;
static building_clock_simulation_t simulation;
static building_clock_simulation_t replay;
static building_clock_scene_snapshot_t snapshot;
static bool no_spontaneous_balance;
static bool diagnose;
static bool no_drunk_delay, no_new_upkeep;

static void setup(uint64_t seed) {
    const building_clock_world_selection_result_t selected = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
}

static void step(uint32_t elapsed) {
    const building_clock_simulation_t before = simulation;
    const building_clock_simulation_step_result_t result = building_clock_simulation_step(&simulation, &world, elapsed);
    assert(result.status == BUILDING_CLOCK_SIMULATION_OK && result.unconsumed_ms == 0U);
    for (uint8_t id = 0U; id < simulation.state.worker_count; id++) {
        const building_clock_worker_t* worker = &simulation.state.workers[id];
        const building_clock_worker_t* previous = &before.state.workers[id];
        /* No quiet-task interruption may snap a worker back to its nav anchor. */
        if (worker->incarnation == previous->incarnation && worker->presence == BUILDING_CLOCK_WORKER_PRESENT && previous->presence == BUILDING_CLOCK_WORKER_PRESENT &&
            before.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE && simulation.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE)
            assert(abs(worker->position.x - previous->position.x) <= (int)(elapsed / BUILDING_CLOCK_WALK_MS_PER_UNIT) + 2);
        if (worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE) {
            continue;
        }
        assert(worker->site_station_id < world.platform_count && worker->site_activity <= BUILDING_CLOCK_UPKEEP_SURVEY);
        const building_clock_platform_t* platform = &world.platforms[worker->site_station_id];
        assert(worker->position.y == platform->surface_y && worker->position.x >= platform->x_start && worker->position.x <= platform->x_end);
        assert(worker->platform_activity_position.y == platform->surface_y && worker->platform_activity_position.x >= platform->x_start && worker->platform_activity_position.x <= platform->x_end);
        assert(worker->current_job_id == BUILDING_CLOCK_INVALID_ID && worker->reserved_edge_id == BUILDING_CLOCK_INVALID_EDGE_ID);
        if (worker->site_partner_id < simulation.state.worker_count) {
            const building_clock_worker_t* partner = &simulation.state.workers[worker->site_partner_id];
            assert(partner->site_partner_id == id && partner->site_station_id == worker->site_station_id);
            assert(abs(worker->platform_activity_position.x - partner->platform_activity_position.x) == 24);
        }
    }
    for (uint8_t id = 0U; id < world.platform_count; id++) {
        const building_clock_upkeep_station_t* station = &simulation.state.upkeep[id];
        if (!station->enabled) {
            continue;
        }
        assert(station->tool_position.y == world.platforms[id].surface_y);
        assert(station->tool_position.x >= world.platforms[id].x_start && station->tool_position.x <= world.platforms[id].x_end);
        if (station->owner_worker_id < simulation.state.worker_count) {
            const building_clock_worker_t* owner = &simulation.state.workers[station->owner_worker_id];
            assert(owner->site_station_id == id && owner->site_activity != BUILDING_CLOCK_UPKEEP_NONE);
            if (owner->site_activity <= BUILDING_CLOCK_UPKEEP_CHECK_TOOLS && owner->site_phase >= BUILDING_CLOCK_UPKEEP_APPROACH) {
                assert(memcmp(&station->tool_position, &owner->position, sizeof(owner->position)) == 0);
            }
        }
    }
}

static void test_binocular_watching(void) {
    setup(UINT64_C(0xf9fd2ded6d5b25c6));
    simulation.state.digits[3].lifecycle = BUILDING_CLOCK_DIGIT_STRUCTURE;
    building_clock_worker_t* worker = &simulation.state.workers[0];
    bool found = false;
    for (uint8_t node = 0U; node < world.navigation.node_count; node++) {
        const building_clock_point_t point = world.navigation.nodes[node].position;
        if (building_clock_navigation_node_capacity(&world, node) >= BUILDING_CLOCK_MAX_WORKERS && building_clock_incidental_path_safe(&simulation, &world, 0U, point, point)) {
            worker->position = point;
            found = true;
            break;
        }
    }
    assert(found);
    for (unsigned event = 0U; event < BUILDING_CLOCK_EVENT_COUNT; event++)
        simulation.incidental_due_ms[event] = UINT64_MAX;
    const building_clock_point_t position = worker->position;
    const building_clock_random_t random = simulation.worker_random;
    assert(building_clock_observation_digit(&world, &simulation.state, position) == 3U);
    assert(building_clock_ambient_advance(&simulation, &world, 0U, 50U));
    assert(worker->state == BUILDING_CLOCK_WORKER_WATCH && worker->observed_digit_id == 3U && worker->state_elapsed_ms == 0U);
    const building_clock_point_t center = building_clock_rect_center(world.digit_work_areas[3].envelope);
    assert((worker->facing == BUILDING_CLOCK_FACING_LEFT) == (center.x < position.x));
    assert(building_clock_ambient_advance(&simulation, &world, 0U, 50U));
    assert(worker->state_elapsed_ms == 50U && memcmp(&worker->position, &position, sizeof(position)) == 0);
    assert(memcmp(&random, &simulation.worker_random, sizeof(random)) == 0);
    simulation.state.digits[3].lifecycle = BUILDING_CLOCK_DIGIT_COMPLETE;
    assert(building_clock_observation_digit(&world, &simulation.state, position) == BUILDING_CLOCK_INVALID_ID);
    assert(building_clock_ambient_advance(&simulation, &world, 0U, 50U));
    assert(worker->observed_digit_id == BUILDING_CLOCK_INVALID_ID);
    worker->current_job_id = 0U;
    assert(!building_clock_ambient_advance(&simulation, &world, 0U, 50U));
    worker->current_job_id = BUILDING_CLOCK_INVALID_ID;
    simulation.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE] = 0U;
    assert(building_clock_ambient_advance(&simulation, &world, 0U, 50U));
    assert(worker->state == BUILDING_CLOCK_WORKER_DRINK && worker->observed_digit_id == BUILDING_CLOCK_INVALID_ID);
    puts("Binocular watching: actual active digit, semantic facing/clock, no RNG or movement, completion and work/break interruption");
}

static void test_living_site(void) {
    const uint64_t seeds[] = {UINT64_C(0x2827ef2c6643fe98), UINT64_C(0x44b05394719c3d48), UINT64_C(0x6a09e667f3bcc909), UINT64_C(0xf9fd2ded6d5b25c6), UINT64_C(0xa678d9daf251c133)};
    unsigned kinds = 0U, families = 0U, interrupted_phases = 0U;
    uint32_t tool_travel = 0U, changed_dust = 0U, meetings = 0U;
    uint64_t active = 0U, moving = 0U, samples = 0U;
    for (unsigned seed = 0U; seed < sizeof(seeds) / sizeof(seeds[0]); seed++) {
        setup(seeds[seed]);
        families |= 1U << world.topology_family;
        replay = simulation;
        for (uint32_t ms = 0U; ms < 180000U; ms += 50U) {
            const building_clock_simulation_state_t before = simulation.state;
            step(50U);
            (void)building_clock_simulation_step(&replay, &world, 50U);
            assert(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
            for (uint8_t id = 0U; id < simulation.state.worker_count; id++) {
                const building_clock_worker_t* worker = &simulation.state.workers[id];
                if (worker->site_activity != BUILDING_CLOCK_UPKEEP_NONE) {
                    kinds |= 1U << worker->site_activity;
                    active++;
                    if ((interrupted_phases & (1U << worker->site_phase)) == 0U) {
                        const building_clock_simulation_t saved = simulation;
                        const uint8_t partner = worker->site_partner_id;
                        const uint8_t station = worker->site_station_id;
                        interrupted_phases |= 1U << worker->site_phase;
                        building_clock_upkeep_interrupt(&simulation, &world, id);
                        assert(simulation.state.workers[id].site_activity == BUILDING_CLOCK_UPKEEP_NONE);
                        assert(memcmp(&saved.state.workers[id].position, &simulation.state.workers[id].position, sizeof(worker->position)) == 0);
                        assert(memcmp(&saved.state.upkeep[station].tool_position, &simulation.state.upkeep[station].tool_position, sizeof(building_clock_point_t)) == 0);
                        if (partner < simulation.state.worker_count) {
                            assert(simulation.state.workers[partner].site_activity == BUILDING_CLOCK_UPKEEP_NONE);
                        }
                        const building_clock_simulation_t interrupted = simulation;
                        building_clock_upkeep_interrupt(&simulation, &world, id);
                        assert(memcmp(&simulation, &interrupted, sizeof(simulation)) == 0);
                        simulation = saved;
                    }
                    if (worker->site_partner_id < simulation.state.worker_count && worker->site_phase == BUILDING_CLOCK_UPKEEP_WORK) {
                        meetings++;
                    }
                }
                moving += memcmp(&before.workers[id].position, &worker->position, sizeof(worker->position)) != 0 ? 1U : 0U;
            }
            for (uint8_t id = 0U; id < world.platform_count; id++) {
                tool_travel += memcmp(&before.upkeep[id].tool_position, &simulation.state.upkeep[id].tool_position, sizeof(building_clock_point_t)) != 0 ? 1U : 0U;
                changed_dust += before.upkeep[id].dust_mask != 0U && simulation.state.upkeep[id].dust_mask == 0U ? 1U : 0U;
            }
            if (ms % 1000U == 0U) {
                const building_clock_simulation_t saved = simulation;
                assert(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK);
                assert(memcmp(&snapshot.state, &simulation.state, sizeof(snapshot.state)) == 0);
                assert(memcmp(&simulation, &saved, sizeof(saved)) == 0);
            }
            samples++;
        }
    }
    printf("Upkeep coverage: families=%u kinds=%u phases=%u meetings=%u cleanups=%u tool-motion=%u\n", families, kinds, interrupted_phases, meetings, changed_dust, tool_travel);
    fflush(stdout);
    assert(families == 31U && kinds == 62U && interrupted_phases == 63U && meetings > 100U && changed_dust > 0U && tool_travel > 1000U);
    printf("Quiet site: 5 families x 180 s, %.2f active / %.2f moving workers, %u dust cleanups, %u tool-motion quanta, %u paired-work quanta; byte-identical replay\n",
           (double)active / (double)samples, (double)moving / (double)samples, changed_dust, tool_travel, meetings);
}

static void test_interruptions(void) {
    setup(UINT64_C(0x6a09e667f3bcc909));
    bool saw_tool = false;
    for (uint32_t ms = 0U; ms < 60000U && !saw_tool; ms += 50U) {
        step(50U);
        for (uint8_t id = 0U; id < simulation.state.worker_count; id++) {
            if (simulation.state.workers[id].site_activity >= BUILDING_CLOCK_UPKEEP_SWEEP && simulation.state.workers[id].site_activity <= BUILDING_CLOCK_UPKEEP_CHECK_TOOLS)
                saw_tool = true;
        }
    }
    assert(saw_tool);
    const building_clock_simple_job_spec_t spec = {.kind = BUILDING_CLOCK_JOB_INSPECT, .priority = 10U, .target_node_id = world.worker_spawns[0].nav_node_id, .action_duration_ms = 500U};
    uint8_t job = BUILDING_CLOCK_INVALID_ID;
    assert(building_clock_simulation_add_job(&simulation, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK);
    for (uint32_t ms = 0U; ms < 30000U && simulation.state.jobs[job].status != BUILDING_CLOCK_JOB_COMPLETE; ms += 50U) {
        step(50U);
    }
    assert(simulation.state.jobs[job].status == BUILDING_CLOCK_JOB_COMPLETE);
    assert(building_clock_simulation_set_time(&simulation, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK);
    (void)building_clock_simulation_step(&simulation, &world, 50U);
    /* Unrelated local upkeep is allowed to continue through the transition. */
}

static void test_post_quiet_transitions(void) {
    const uint8_t minutes[] = {37U, 31U, 38U};
    unsigned under_minute = 0U;
    uint32_t maximum = 0U;
    uint64_t total = 0U;
    for (unsigned scenario = 0U; scenario < 3U; scenario++) {
        unsigned scenario_under = 0U;
        for (unsigned seed = 0U; seed < 32U; seed++) {
            setup(UINT64_C(0x6a09e667f3bcc909) + UINT64_C(0x9e3779b97f4a7c15) * seed);
            assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
            if (no_spontaneous_balance)
                simulation.incident_policy.balance_interval_ms = 0U; /* Host-only causal A/B; preserve all other initial random state. */
            assert(building_clock_simulation_set_time(&simulation, &world, 14U, minutes[scenario]) == BUILDING_CLOCK_SIMULATION_OK);
            for (uint32_t ms = 0U; ms < 15000U + seed * 250U; ms += 50U) {
                (void)building_clock_simulation_step(&simulation, &world, 50U);
            }
            assert(building_clock_simulation_set_time(&simulation, &world, 14U, (uint8_t)(minutes[scenario] + 1U)) == BUILDING_CLOCK_SIMULATION_OK);
            /* Counterfactual host diagnostics only; never firmware settings.
             * Keep the identical quiet-period starting state for these A/Bs. */
            if (no_new_upkeep)
                for (unsigned kind = BUILDING_CLOCK_EVENT_TEA; kind <= BUILDING_CLOCK_EVENT_PLAN; kind++)
                    simulation.incidental_due_ms[kind] = UINT64_MAX;
            uint32_t elapsed = 0U;
            uint32_t drunk_ms = 0U, balance_ms = 0U, claimed_ms = 0U, upkeep_ms = 0U;
            uint32_t first_clear = 0U, first_place = 0U, first_finish = 0U;
            while (building_clock_simulation_transition_active(&simulation) && elapsed < 120000U) {
                if (no_drunk_delay)
                    for (unsigned worker = 0U; worker < simulation.state.worker_count; worker++)
                        simulation.state.workers[worker].drunk_until_ms = 0U;
                (void)building_clock_simulation_step(&simulation, &world, 50U);
                elapsed += 50U;
                if (diagnose) {
                    for (uint8_t w = 0U; w < simulation.state.worker_count; w++) {
                        const building_clock_worker_t* worker = &simulation.state.workers[w];
                        drunk_ms += worker->drunk_until_ms > simulation.state.elapsed_ms ? 50U : 0U;
                        balance_ms += worker->balance.duration_ms != 0U ? 50U : 0U;
                        claimed_ms += building_clock_retaliation_claims_worker(&simulation, w) ? 50U : 0U;
                        upkeep_ms += worker->site_activity != BUILDING_CLOCK_UPKEEP_NONE ? 50U : 0U;
                    }
                    for (uint8_t d = 0U; d < BUILDING_CLOCK_DIGIT_COUNT; d++) {
                        const unsigned phase = simulation.state.digits[d].lifecycle;
                        if (phase == BUILDING_CLOCK_DIGIT_CLEARING && first_clear == 0U)
                            first_clear = elapsed;
                        if (phase == BUILDING_CLOCK_DIGIT_FOUNDATION && first_place == 0U)
                            first_place = elapsed;
                        if (phase == BUILDING_CLOCK_DIGIT_FINISHING && first_finish == 0U)
                            first_finish = elapsed;
                    }
                }
            }
            if (diagnose)
                printf("CASE minute=%u root=%u seed=%016" PRIx64
                       " family=%u stable=%u clear=%u foundation=%u finishing=%u drunk_worker_ms=%u balance_worker_ms=%u claimed_worker_ms=%u upkeep_worker_ms=%u\n",
                       minutes[scenario], seed, world.replay.root_seed, world.topology_family, elapsed, first_clear, first_place, first_finish, drunk_ms, balance_ms, claimed_ms, upkeep_ms);
            assert(!building_clock_simulation_transition_active(&simulation) && simulation.metrics.evacuation_failures == 0U);
            under_minute += elapsed <= 60000U ? 1U : 0U;
            scenario_under += elapsed <= 60000U ? 1U : 0U;
            total += elapsed;
            if (elapsed > maximum) {
                maximum = elapsed;
            }
            /* Exercise an unfinished next rollover, then verify claims cannot leak. */
            assert(building_clock_simulation_set_time(&simulation, &world, 14U, 39U) == BUILDING_CLOCK_SIMULATION_OK);
            (void)building_clock_simulation_step(&simulation, &world, 1000U);
            assert(building_clock_simulation_set_time(&simulation, &world, 14U, 40U) == BUILDING_CLOCK_SIMULATION_OK);
        }
        printf("After quiet work: 14:%02u->14:%02u %u/32 within 60 s\n", minutes[scenario], minutes[scenario] + 1U, scenario_under);
    }
    printf("After quiet work: %u/96 within 60 s, mean=%" PRIu64 " ms max=%u ms, no timeout/evacuation failures\n", under_minute, total / 96U, maximum);
    assert(under_minute >= 87U);
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IOLBF, 0U);
    for (int arg = 1; arg < argc; arg++) {
        if (strcmp(argv[arg], "--diagnose") == 0)
            diagnose = true;
        else if (strcmp(argv[arg], "--no-spontaneous-balance") == 0)
            no_spontaneous_balance = true;
        else if (strcmp(argv[arg], "--no-drunk-delay") == 0)
            no_drunk_delay = true;
        else if (strcmp(argv[arg], "--no-new-upkeep") == 0)
            no_new_upkeep = true;
        else
            assert(!"Unknown host diagnostic option");
    }
    if (argc > 1) {
        test_post_quiet_transitions();
        return 0;
    }
    assert(argc == 1);
    test_binocular_watching();
    test_living_site();
    test_interruptions();
    test_post_quiet_transitions();
    printf("Memory: worker=%zu station=%zu state=%zu context=%zu snapshot=%zu bytes\n", sizeof(building_clock_worker_t), sizeof(building_clock_upkeep_station_t),
           sizeof(building_clock_simulation_state_t), sizeof(building_clock_simulation_t), sizeof(building_clock_scene_snapshot_t));
    return 0;
}
