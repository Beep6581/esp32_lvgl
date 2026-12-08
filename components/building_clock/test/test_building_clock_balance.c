#include "building_clock_accidents.h"
#include "building_clock_generator.h"
#include "building_clock_geometry.h"
#include "building_clock_scene.h"
#include "building_clock_world_selection.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef NDEBUG
#error "Balance tests require assertions"
#endif

static building_clock_world_t world;
static building_clock_simulation_t s, replay;

static void fixture(bool raised) {
    memset(&world, 0, sizeof(world));
    world.date_band.y = 420;
    world.platform_count = 3U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 20, .x_end = 200, .surface_y = 100};
    world.platforms[1] = (building_clock_platform_t){.x_start = 120, .x_end = 200, .surface_y = 90};
    world.platforms[2] = (building_clock_platform_t){.x_start = 20, .x_end = 400, .surface_y = 350};
    world.navigation.node_count = 2U;
    world.worker_spawn_count = 2U;
    for (uint8_t id = 0U; id < 2U; id++) {
        const building_clock_point_t p = {(int16_t)(100 + id * (raised ? 30 : 20)), (int16_t)(raised && id == 1U ? 90 : 100)};
        world.navigation.nodes[id] = (building_clock_nav_node_t){.position = p, .kind = BUILDING_CLOCK_NAV_NODE_PLATFORM_ENDPOINT};
        world.worker_spawns[id] = (building_clock_worker_spawn_t){.nav_node_id = id, .position = p};
    }
    assert(building_clock_simulation_init(&s, &world, 2U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_accidents_set_interval(&s, 0U));
    building_clock_incident_policy_t p = s.incident_policy;
    p.balance_interval_ms = 0U;
    p.retaliation_per_mille = 0U; /* Isolate balance ownership from intentional retaliation cancellation. */
    p.recovery_min_ms = p.recovery_max_ms = 2500U;
    p.edge_fall_per_mille = p.bottle_edge_fall_per_mille = 0U;
    assert(building_clock_incidents_set_policy(&s, &p));
}

static void step(uint32_t duration) {
    for (uint32_t t = 0U; t < duration; t += 50U) {
        assert(building_clock_simulation_step(&s, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(building_clock_simulation_step(&replay, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(memcmp(&s, &replay, sizeof(s)) == 0);
    }
}

static void release(void) {
    s.state.bottle_throws[0] = (building_clock_bottle_throw_t){.elapsed_ms = s.state.elapsed_ms + 1U, .origin = s.state.workers[0].position, .direction = -1};
}

static void contacts(void) {
    for (unsigned raised = 0U; raised < 2U; raised++) {
        fixture(raised != 0U);
        release();
        replay = s;
        step(500U);
        const building_clock_bottle_throw_t hit = s.state.bottle_throws[0];
        assert(hit.hit_kind == (raised != 0U ? BUILDING_CLOCK_BALANCE_BOTTLE_BODY : BUILDING_CLOCK_BALANCE_BOTTLE_HEAD));
        assert(hit.hit_worker_id == 1U && s.state.workers[0].balance.duration_ms == 0U);
        assert(hit.hit_position.x == building_clock_bottle_position(hit.origin, hit.direction, hit.hit_age_ms).x);
        assert(hit.hit_position.y == building_clock_bottle_position(hit.origin, hit.direction, hit.hit_age_ms).y);
        assert(s.state.workers[1].balance.started_ms == hit.elapsed_ms + hit.hit_age_ms);
        assert(s.state.workers[1].balance.duration_ms == 2500U);
        const building_clock_point_t position = s.state.workers[1].position;
        step(1000U);
        assert(memcmp(&hit, &s.state.bottle_throws[0], sizeof(hit)) == 0);
        assert(memcmp(&position, &s.state.workers[1].position, sizeof(position)) == 0);
        step(2000U);
        assert(s.state.balance_events.bottle_hits == 1U && s.state.balance_events.recovered == 1U && s.state.workers[1].balance.duration_ms == 0U);
        printf("%s contact age=%u position=%d,%d: latched once, recovered, replay exact\n", raised != 0U ? "Body" : "Head", hit.hit_age_ms, hit.hit_position.x, hit.hit_position.y);
    }
    fixture(false);
    s.incident_policy.bottle_collisions = false;
    release();
    replay = s;
    step(1000U);
    assert(s.state.balance_events.bottle_hits == 0U);
    fixture(false);
    s.state.workers[1].position.y = 140;
    release();
    replay = s;
    step(1000U);
    assert(s.state.balance_events.bottle_hits == 0U); /* The source platform catches the bottle first. */
}

static void ownership(void) {
    fixture(false);
    const building_clock_simple_job_spec_t spec = {.kind = BUILDING_CLOCK_JOB_INSPECT, .target_node_id = 1U, .priority = 10U, .action_duration_ms = 1000U};
    uint8_t job;
    assert(building_clock_simulation_add_job(&s, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK);
    replay = s;
    step(50U);
    assert(s.state.jobs[job].reserved_worker_id == 1U);
    release();
    replay = s;
    step(500U);
    const uint32_t progress = s.state.workers[1].state_elapsed_ms;
    assert(s.state.workers[1].balance.duration_ms != 0U);
    step(1000U);
    assert(s.state.jobs[job].status == BUILDING_CLOCK_JOB_ACTIVE && s.state.workers[1].current_job_id == job && s.state.workers[1].state_elapsed_ms == progress);
    step(3000U);
    assert(s.state.jobs[job].status == BUILDING_CLOCK_JOB_COMPLETE && s.state.workers[1].current_job_id == BUILDING_CLOCK_INVALID_ID);
    fixture(false);
    s.state.used_load_slot_count = 1U;
    s.state.loads[0] = (building_clock_load_t){.status = BUILDING_CLOCK_LOAD_CARRIED, .quantity = 3U, .carrier_worker_id = 1U, .position = s.state.workers[1].position};
    s.state.workers[1].carried_load_id = 0U;
    release();
    replay = s;
    step(1000U);
    assert(s.state.workers[1].balance.duration_ms != 0U && !s.state.workers[1].balance.fall_pending);
    assert(s.state.loads[0].status == BUILDING_CLOCK_LOAD_CARRIED && s.state.loads[0].quantity == 3U && s.state.loads[0].carrier_worker_id == 1U && s.state.workers[1].carried_load_id == 0U);
    fixture(false);
    assert(building_clock_simulation_add_job(&s, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK);
    replay = s;
    step(50U);
    assert(building_clock_balance_trigger(&s, &world, 1U, BUILDING_CLOCK_BALANCE_BOTTLE_BODY));
    assert(building_clock_simulation_cancel_job(&s, &world, job) == BUILDING_CLOCK_SIMULATION_OK);
    assert(s.state.workers[1].current_job_id == BUILDING_CLOCK_INVALID_ID && s.state.jobs[job].reserved_worker_id == BUILDING_CLOCK_INVALID_ID);
    replay = s;
    step(4000U);
    assert(s.state.workers[1].balance.duration_ms == 0U);
    fixture(false);
    assert(building_clock_balance_trigger(&s, &world, 1U, BUILDING_CLOCK_BALANCE_STUMBLE));
    s.state.workers[1].route_purpose = BUILDING_CLOCK_WORKER_ROUTE_EVACUATION;
    building_clock_balance_step(&s, &world);
    assert(s.state.workers[1].balance.duration_ms == 0U && s.state.balance_events.interrupted == 1U);
    puts("Ordinary work retains ownership/progress, resumes and completes; evacuation preempts balance");
}

static void safe_edge(void) {
    const building_clock_world_selection_result_t result = building_clock_select_world(&world, UINT64_C(0x6a09e667f3bcc909), BUILDING_CLOCK_GENERATOR_VERSION);
    assert(result.status <= BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    bool found = false;
    for (uint8_t node = 0U; node < world.navigation.node_count && !found; node++) {
        assert(building_clock_simulation_init(&s, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
        assert(building_clock_simulation_set_time(&s, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
        s.accident_interval_ms = 0U;
        building_clock_incident_policy_t p = s.incident_policy;
        p.balance_interval_ms = 0U;
        p.recovery_min_ms = p.recovery_max_ms = 2500U;
        p.edge_fall_per_mille = 1000U; /* Test-only forced fatal outcome. */
        assert(building_clock_incidents_set_policy(&s, &p));
        building_clock_navigation_release_owner(&s.navigation, 0U);
        s.state.workers[0].current_node_id = node;
        s.state.workers[0].position = world.navigation.nodes[node].position;
        assert(building_clock_navigation_reserve_node(&world, &s.navigation, node, 0U) <= BUILDING_CLOCK_RESERVATION_ALREADY_HELD);
        if (building_clock_balance_trigger(&s, &world, 0U, BUILDING_CLOCK_BALANCE_STUMBLE))
            found = s.state.workers[0].balance.fall_pending;
    }
    assert(found);
}

static void risks_and_replacement(void) {
    safe_edge();
    const building_clock_simulation_t base = s;
    unsigned sober_hits = 0U, drunk_hits = 0U;
    for (unsigned seed = 0U; seed < 1000U; seed++) {
        bool sober_stumble = false;
        for (unsigned drunk = 0U; drunk < 2U; drunk++) {
            s = base;
            s.state.workers[0].balance.duration_ms = 0U;
            s.state.workers[0].drunk_until_ms = drunk != 0U ? 10000U : 0U;
            s.incident_policy.edge_fall_per_mille = 120U;
            building_clock_random_init(&s.accident_random, seed);
            assert(building_clock_balance_trigger(&s, &world, 0U, BUILDING_CLOCK_BALANCE_STUMBLE));
            if (drunk == 0U)
                sober_stumble = s.state.workers[0].balance.fall_pending;
            else
                assert(sober_stumble == s.state.workers[0].balance.fall_pending); /* No second multiplier on spontaneous falls. */
            s.state.workers[0].balance.duration_ms = 0U;
            s.incident_policy.bottle_edge_fall_per_mille = 650U;
            building_clock_random_init(&s.accident_random, seed);
            building_clock_random_t expected = s.accident_random;
            (void)building_clock_random_range(&expected, 2500U, 2501U);
            const uint32_t roll = building_clock_random_bounded(&expected, 1000U);
            assert(building_clock_balance_trigger(&s, &world, 0U, BUILDING_CLOCK_BALANCE_BOTTLE_HEAD));
            assert(s.state.workers[0].balance.fall_pending == (roll < (drunk != 0U ? 950U : 650U)));
            if (drunk != 0U)
                drunk_hits += s.state.workers[0].balance.fall_pending ? 1U : 0U;
            else
                sober_hits += s.state.workers[0].balance.fall_pending ? 1U : 0U;
        }
    }
    s = base;
    replay = s;
    step(30000U);
    assert(s.state.accident.deaths == 1U && s.state.accident.replacements == 1U && s.state.balance_events.falls == 1U);
    s = base;
    s.incident_policy.bottle_collisions = false;
    s.incident_policy.retaliation_per_mille = 0U;
    assert(building_clock_simulation_set_time(&s, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK);
    replay = s;
    step(180000U);
    assert(!building_clock_simulation_transition_active(&s) && s.state.accident.deaths <= 1U && s.metrics.evacuation_failures == 0U);
    printf("Edge hits: sober=%u/1000 drunken=%u/1000; spontaneous fall decision not multiplied twice; real generated-world death/replacement replay exact\n", sober_hits, drunk_hits);
}

static void validation(void) {
    fixture(false);
    building_clock_incident_policy_t p = s.incident_policy;
    p.recovery_min_ms = 3001U;
    assert(!building_clock_incidents_set_policy(&s, &p));
    assert(!building_clock_balance_trigger(&s, &world, BUILDING_CLOCK_INVALID_ID, BUILDING_CLOCK_BALANCE_STUMBLE));
    building_clock_scene_snapshot_t scene;
    s.state.workers[0].balance.duration_ms = 3001U;
    assert(building_clock_scene_capture(&world, &s, &scene) == BUILDING_CLOCK_SCENE_INVALID_STATE);
}

static void collision_cost(void) {
    fixture(false);
    s.state.worker_count = BUILDING_CLOCK_MAX_WORKERS;
    building_clock_point_t previous[BUILDING_CLOCK_MAX_WORKERS];
    for (uint8_t id = 0U; id < s.state.worker_count; id++) {
        s.state.workers[id] = s.state.workers[0];
        s.state.workers[id].position = (building_clock_point_t){400, 350};
    }
    for (uint8_t id = 0U; id < s.state.worker_count; id++)
        previous[id] = building_clock_worker_presentation_position(&world, &s.state, id);
    s.state.elapsed_ms = 400U;
    for (unsigned count = 0U; count <= BUILDING_CLOCK_MAX_WORKERS; count += count == 0U ? 1U : BUILDING_CLOCK_MAX_WORKERS - 1U) {
        memset(s.state.bottle_throws, 0, sizeof(s.state.bottle_throws));
        for (unsigned id = 0U; id < count; id++)
            s.state.bottle_throws[id] = (building_clock_bottle_throw_t){.elapsed_ms = 300U, .origin = {40, 100}, .direction = 1};
        const clock_t start = clock();
        for (unsigned repeat = 0U; repeat < 10000U; repeat++)
            building_clock_bottles_step(&s, &world, previous, (uint16_t)((1U << BUILDING_CLOCK_MAX_WORKERS) - 1U), 50U);
        printf("Collision host CPU: %u flying bottles, %u workers, %.3f us/update (not ESP32 timing)\n", count, BUILDING_CLOCK_MAX_WORKERS, (double)(clock() - start) * 1e6 / CLOCKS_PER_SEC / 10000.0);
    }
}

int main(void) {
    contacts();
    ownership();
    risks_and_replacement();
    validation();
    collision_cost();
    printf("Sizes: worker=%zu bottle=%zu state=%zu simulation=%zu; no particle or collision containers\n", sizeof(building_clock_worker_t), sizeof(building_clock_bottle_throw_t),
           sizeof(building_clock_simulation_state_t), sizeof(building_clock_simulation_t));
    return 0;
}
