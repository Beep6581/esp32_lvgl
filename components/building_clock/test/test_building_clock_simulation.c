#include "building_clock_accidents.h"
#include "building_clock_events.h"
#include "building_clock_generator.h"
#include "building_clock_simulation.h"
#include "building_clock_world_selection.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GENERATED_WORLD_COUNT 16U
#define GENERATED_RUN_MS 60000U
#define LONG_RUN_MS 180000U
#define LONG_RUN_FEED_MS 120000U

static unsigned int failures;

static void expect_true(bool condition, const char* description) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", description);
        failures++;
    }
}

static void initialize_world(building_clock_world_t* world, uint8_t node_count) {
    memset(world, 0, sizeof(*world));
    world->replay.worker_behavior_seed = UINT64_C(0x123456789abcdef0);
    world->navigation.node_count = node_count;
    for (uint8_t node = 0U; node < node_count; node++) {
        world->navigation.nodes[node] = (building_clock_nav_node_t){
            .kind = BUILDING_CLOCK_NAV_NODE_PLATFORM_ENDPOINT,
            .position = {.x = (int16_t)(node * 20U), .y = 100},
        };
    }
}

static void add_spawn(building_clock_world_t* world, uint8_t node_id) {
    building_clock_worker_spawn_t* spawn = &world->worker_spawns[world->worker_spawn_count++];
    spawn->nav_node_id = node_id;
    spawn->position = world->navigation.nodes[node_id].position;
}

static uint16_t add_edge(building_clock_world_t* world, uint8_t from, uint8_t to, building_clock_nav_edge_kind_t kind, uint16_t cost, uint8_t capacity) {
    const uint16_t edge_id = world->navigation.edge_count++;
    world->navigation.edges[edge_id] = (building_clock_nav_edge_t){
        .from_node_id = from,
        .to_node_id = to,
        .kind = kind,
        .traversal_cost = cost,
        .capacity = capacity,
        .flags = BUILDING_CLOCK_NAV_EDGE_BIDIRECTIONAL,
        .temp_attachment_set_id = BUILDING_CLOCK_INVALID_ID,
    };
    return edge_id;
}

static building_clock_simple_job_spec_t job_spec(building_clock_job_kind_t kind, uint8_t target_node_id, uint16_t required_capability, uint32_t action_duration_ms) {
    return (building_clock_simple_job_spec_t){
        .kind = kind,
        .priority = 10U,
        .target_node_id = target_node_id,
        .required_worker_capabilities = required_capability,
        .action_duration_ms = action_duration_ms,
    };
}

static void run_for(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t duration_ms, uint32_t step_ms) {
    for (uint32_t elapsed = 0U; elapsed < duration_ms; elapsed += step_ms) {
        const building_clock_simulation_step_result_t result = building_clock_simulation_step(simulation, world, step_ms);
        expect_true(result.status == BUILDING_CLOCK_SIMULATION_OK && result.processed_ms == step_ms, "simulation step processes requested elapsed time");
    }
}

static bool all_edge_reservations_clear(const building_clock_world_t* world, const building_clock_simulation_t* simulation) {
    for (uint16_t edge = 0U; edge < world->navigation.edge_count; edge++) {
        if (building_clock_navigation_edge_owner_mask(world, &simulation->navigation, edge) != 0U) {
            return false;
        }
    }
    return true;
}

static bool worker_occupancy_is_consistent(const building_clock_world_t* world, const building_clock_simulation_t* simulation) {
    for (uint8_t worker_id = 0U; worker_id < simulation->state.worker_count; worker_id++) {
        const building_clock_worker_t* worker = &simulation->state.workers[worker_id];
        const uint16_t worker_bit = (uint16_t)(1U << worker_id);
        for (uint8_t node = 0U; node < world->navigation.node_count; node++) {
            const bool owns_node = (building_clock_navigation_node_owner_mask(world, &simulation->navigation, node) & worker_bit) != 0U;
            const bool in_transit_or_waiting = worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_NONE &&
                                               (worker->state == BUILDING_CLOCK_WORKER_WALK || worker->state == BUILDING_CLOCK_WORKER_CLIMB || worker->state == BUILDING_CLOCK_WORKER_WAIT);
            const bool expected = node == worker->reserved_destination_node_id || (!in_transit_or_waiting && node == worker->current_node_id);
            if (owns_node != expected) {
                return false;
            }
        }
    }
    return true;
}

static void test_drunk_walk_speed(void) {
    building_clock_worker_t worker = {.drunk_until_ms = 10000U};
    uint32_t split = 0U;
    for (uint32_t t = 1U; t <= 300U; t++)
        split += building_clock_worker_walk_elapsed(&worker, t, 1U);
    expect_true(split == 100U && building_clock_worker_walk_elapsed(&worker, 300U, 300U) == 100U, "drunken walking is exactly one-third speed without losing fractional milliseconds");
    worker.drunk_until_ms = 125U;
    expect_true(building_clock_worker_walk_elapsed(&worker, 300U, 300U) == 216U, "expiry restores normal speed within the same update");
    for (unsigned climb = 0U; climb < 2U; climb++) {
        building_clock_world_t world;
        initialize_world(&world, 2U);
        add_spawn(&world, 0U);
        add_edge(&world, 0U, 1U, climb != 0U ? BUILDING_CLOCK_NAV_EDGE_CLIMB : BUILDING_CLOCK_NAV_EDGE_WALK, 100U, 2U);
        for (unsigned mode = 0U; mode < 3U; mode++) {
            building_clock_simulation_t s;
            expect_true(building_clock_simulation_init(&s, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "speed fixture initializes");
            s.state.workers[0].drunk_until_ms = mode == 0U ? 0U : mode == 1U ? 10000U : 125U;
            const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 1U, 0U, 500U);
            uint8_t job;
            expect_true(building_clock_simulation_add_job(&s, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK, "speed fixture job is assigned");
            building_clock_simulation_t replay = s;
            run_for(&s, &world, 300U, 50U);
            run_for(&replay, &world, 300U, 50U);
            const uint32_t expected = climb != 0U || mode == 0U ? 300U : mode == 1U ? 100U : 216U;
            expect_true(s.state.workers[0].state_elapsed_ms == expected, "walking slows threefold, expiry is continuous, ladder speed is unchanged");
            expect_true(memcmp(&s, &replay, sizeof(s)) == 0, "slower movement replays identically");
        }
    }
    for (unsigned upkeep = 0U; upkeep < 2U; upkeep++) {
        for (unsigned drunk = 0U; drunk < 2U; drunk++) {
            building_clock_world_t world;
            initialize_world(&world, 1U);
            world.navigation.nodes[0].position.x = 200;
            world.platform_count = 1U;
            world.platforms[0] = (building_clock_platform_t){.x_start = 10, .x_end = 400, .surface_y = 100};
            add_spawn(&world, 0U);
            building_clock_simulation_t s;
            expect_true(building_clock_simulation_init(&s, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "local speed fixture initializes");
            building_clock_worker_t* w = &s.state.workers[0];
            w->drunk_until_ms = drunk != 0U ? 10000U : 0U;
            w->platform_activity_position = (building_clock_point_t){300, 100};
            w->platform_activity_phase = upkeep != 0U ? BUILDING_CLOCK_PLATFORM_UPKEEP : BUILDING_CLOCK_PLATFORM_WALK_OUT;
            if (upkeep != 0U) {
                w->site_activity = BUILDING_CLOCK_UPKEEP_SURVEY;
                w->site_phase = BUILDING_CLOCK_UPKEEP_APPROACH;
                w->site_station_id = 0U;
            }
            run_for(&s, &world, 300U, 50U);
            expect_true(w->position.x == (drunk != 0U ? 208 : 225), "platform strolls and upkeep walks use the same one-third speed");
        }
    }
    building_clock_world_t world;
    initialize_world(&world, 3U);
    add_spawn(&world, 0U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 10U, 2U);
    add_edge(&world, 1U, 2U, BUILDING_CLOCK_NAV_EDGE_WALK, 10U, 2U);
    building_clock_simulation_t s;
    expect_true(building_clock_simulation_init(&s, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "short-route speed fixture initializes");
    s.state.workers[0].drunk_until_ms = 10000U;
    const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 2U, 0U, 500U);
    uint8_t job;
    expect_true(building_clock_simulation_add_job(&s, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK, "short-route speed job assigned");
    run_for(&s, &world, 750U, 50U);
    expect_true(s.state.workers[0].current_node_id == 2U && s.state.workers[0].state_elapsed_ms == 30U, "two 120-ms walks take 720 real ms while drunk, leaving 30 ms for the unchanged target action");
}

static void test_drinking_opportunities(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    add_spawn(&world, 0U);
    add_spawn(&world, 1U);
    building_clock_simulation_t s;
    expect_true(building_clock_simulation_init(&s, &world, 2U) == BUILDING_CLOCK_SIMULATION_OK, "bottle fixture initializes");
    s.state.clock_initialized = true;
    building_clock_incident_policy_t policy = s.incident_policy;
    policy.balance_interval_ms = 0U;
    policy.bottle_collisions = false;
    expect_true(building_clock_incidents_set_policy(&s, &policy) && building_clock_accidents_set_interval(&s, 0U), "bottle admission isolates collision and fatal policies");
    world.platform_count = 1U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 0, .x_end = 80, .surface_y = 100};
    /* Isolate admission and real bottle release from other site activities. */
    for (unsigned kind = 0U; kind < BUILDING_CLOCK_EVENT_COUNT; kind++)
        s.incidental_due_ms[kind] = UINT64_MAX;
    unsigned releases = 0U, forward = 0U;
    for (unsigned round = 0U; round < 8U; round++) {
        s.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE] = s.state.elapsed_ms;
        s.state.workers[1].behavior_timer_ms = 950U;
        s.state.workers[1].state = BUILDING_CLOCK_WORKER_IDLE;
        const uint64_t before = s.state.bottle_throws[0].elapsed_ms > s.state.bottle_throws[1].elapsed_ms ? s.state.bottle_throws[0].elapsed_ms : s.state.bottle_throws[1].elapsed_ms;
        building_clock_simulation_t replay = s;
        for (unsigned step = 0U; step < 82U; step++) {
            (void)building_clock_simulation_step(&s, &world, 50U);
            (void)building_clock_simulation_step(&replay, &world, 50U);
            expect_true(memcmp(&s, &replay, sizeof(s)) == 0, "break choices, throws and drunken status replay identically");
        }
        const unsigned owner = s.state.bottle_throws[0].elapsed_ms > before ? 0U : 1U;
        const bool released = s.state.bottle_throws[owner].elapsed_ms > before;
        expect_true(released, "a due screen-wide drink releases one physical bottle");
        if (released) {
            releases++;
            forward += s.state.workers[owner].throw_forward ? 1U : 0U;
            expect_true(s.state.workers[owner].drunk_until_ms == s.state.bottle_throws[owner].elapsed_ms + BUILDING_CLOCK_DRUNK_MS, "drunken after-effect has a fixed simulation-time expiry");
        }
    }
    expect_true(releases == 8U && forward > 0U && forward < 8U, "site-wide opportunities preserve both physical throw directions");
}

static void test_break_spacing_and_cart_interruption(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    world.platform_count = 1U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 10, .x_end = 400, .surface_y = 100};
    world.navigation.nodes[0].position.x = 200;
    world.navigation.nodes[1].position.x = 300;
    for (unsigned i = 0U; i < 4U; i++)
        add_spawn(&world, 0U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 100U, 2U);
    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 4U) == BUILDING_CLOCK_SIMULATION_OK, "break fixture initializes");
    simulation.state.clock_initialized = true;
    building_clock_simulation_t replay = simulation;
    for (unsigned ms = 0U; ms < 4000U; ms += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        (void)building_clock_simulation_step(&replay, &world, 50U);
        expect_true(memcmp(&simulation, &replay, sizeof(simulation)) == 0, "off-duty walks and poses replay identically");
        expect_true(worker_occupancy_is_consistent(&world, &simulation), "local platform walking retains its broad-area occupancy without graph-edge leaks");
    }
    for (unsigned a = 0U; a < 4U; a++) {
        for (unsigned b = a + 1U; b < 4U; b++) {
            const int dx = simulation.state.workers[a].position.x - simulation.state.workers[b].position.x;
            const bool moving = simulation.state.workers[a].state == BUILDING_CLOCK_WORKER_WALK || simulation.state.workers[b].state == BUILDING_CLOCK_WORKER_WALK;
            expect_true(moving || dx <= -22 || dx >= 22, "stationary colleagues occupy separate real platform positions; walkers may pass in platform depth");
        }
    }

    world.worker_spawn_count = 1U;
    world.navigation.nodes[0].position.x = 100;
    world.cart_route_count = 1U;
    world.cart_routes[0].stop_count = 2U;
    world.cart_routes[0].stops[0].position = (building_clock_point_t){140, 100};
    world.cart_routes[0].stops[1].position = (building_clock_point_t){260, 100};
    world.debris_bay_count = 1U;
    world.debris_bays[0].area = (building_clock_rect_t){190, 118, 20, 18};
    world.debris_bays[0].access_node_id = 0U;
    world.depot_count = 1U;
    world.depots[0].area = (building_clock_rect_t){10, 70, 24, 24};
    expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "cart fixture initializes");
    simulation.state.clock_initialized = true;
    simulation.state.recovery_sacks[0] = 3U;
    replay = simulation;
    bool saw_push = false, interrupted = false;
    uint8_t interrupt_job = BUILDING_CLOCK_INVALID_ID;
    uint16_t parked_progress = 0U;
    for (unsigned ms = 0U; ms < 8000U; ms += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        (void)building_clock_simulation_step(&replay, &world, 50U);
        expect_true(memcmp(&simulation, &replay, sizeof(simulation)) == 0, "cart movement and preemption replay identically");
        expect_true(worker_occupancy_is_consistent(&world, &simulation), "cart operator returns to graph reservations cleanly");
        const building_clock_cart_t* cart = &simulation.state.carts[0];
        if (!interrupted && cart->status == BUILDING_CLOCK_CART_MOVING && cart->route_progress_per_mille > 200U) {
            saw_push = simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_PUSH;
            parked_progress = cart->route_progress_per_mille;
            const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 1U, 0U, 100U);
            uint8_t job;
            expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK, "construction can reclaim a cart operator");
            interrupt_job = job;
            expect_true(building_clock_simulation_add_job(&replay, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK, "replay receives identical new work");
            interrupted = true;
        } else if (interrupted && simulation.metrics.jobs_completed == 0U) {
            expect_true(cart->operator_worker_id == BUILDING_CLOCK_INVALID_ID && cart->route_progress_per_mille == parked_progress,
                        "interrupted cart parks at its actual intermediate position without snapping to a stop");
        }
    }
    expect_true(saw_push && interrupted && interrupt_job < BUILDING_CLOCK_MAX_JOBS && simulation.state.jobs[interrupt_job].status == BUILDING_CLOCK_JOB_COMPLETE,
                "worker visibly pushes then returns to useful graph work");
}

static void test_loaded_cart_delivery(void) {
    for (uint8_t side = 0U; side < 2U; side++) {
        building_clock_world_t world;
        initialize_world(&world, 2U);
        world.platform_count = 1U;
        world.platforms[0] = (building_clock_platform_t){.x_start = 10, .x_end = 400, .surface_y = 100};
        world.navigation.nodes[0].position.x = 100;
        world.navigation.nodes[1].position.x = 300;
        add_spawn(&world, 0U);
        add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 200U, 2U);
        world.cart_route_count = 1U;
        world.cart_routes[0].stop_count = 2U;
        world.cart_routes[0].stops[0].position = (building_clock_point_t){140, 100};
        world.cart_routes[0].stops[1].position = (building_clock_point_t){260, 100};
        world.debris_bay_count = 1U;
        world.debris_bays[0].area = (building_clock_rect_t){191, 118, 20, 18};
        world.debris_bays[0].access_node_id = 0U;
        world.depot_count = 1U;
        world.depots[0].area = (building_clock_rect_t){side == 0U ? 10 : 370, 70, 24, 24};
        building_clock_simulation_t simulation;
        expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "loaded cart fixture initializes");
        simulation.state.clock_initialized = true;
        simulation.state.recovery_sacks[0] = 6U;
        building_clock_simulation_t replay = simulation;
        bool saw_loaded_push = false, saw_unloading = false;
        for (uint32_t ms = 0U; ms < 60000U; ms += 50U) {
            (void)building_clock_simulation_step(&simulation, &world, 50U);
            (void)building_clock_simulation_step(&replay, &world, 50U);
            expect_true(memcmp(&simulation, &replay, sizeof(simulation)) == 0, "loaded recovery trolley replays identically");
            const building_clock_cart_t* cart = &simulation.state.carts[0];
            saw_loaded_push |= cart->rubble_sacks > 0U && cart->status == BUILDING_CLOCK_CART_MOVING;
            saw_unloading |= cart->status == BUILDING_CLOCK_CART_UNLOADING;
            expect_true(cart->rubble_sacks <= 4U && simulation.state.recovery_sacks[0] + cart->rubble_sacks + simulation.metrics.rubble_sacks_recovered == 6U,
                        "two trolley loads conserve every sack through loading, hauling and unloading");
        }
        expect_true(saw_loaded_push && saw_unloading && simulation.metrics.rubble_sacks_recovered == 6U && simulation.metrics.trolley_loads_delivered == 2U,
                    "trolley finishes interior-stop collection and depot-side delivery in either direction");
    }
}

static void test_optional_rope_tending(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    world.platform_count = 1U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 10, .x_end = 400, .surface_y = 100};
    world.navigation.nodes[0].position.x = 100;
    world.navigation.nodes[1].position.x = 140;
    add_spawn(&world, 0U);
    add_spawn(&world, 1U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 40U, 2U);
    building_clock_simulation_t initial;
    expect_true(building_clock_simulation_init(&initial, &world, 2U) == BUILDING_CLOCK_SIMULATION_OK, "optional tender fixture initializes");
    initial.state.workers[0].position.y = 140;
    initial.state.workers[0].rope = (building_clock_rope_t){.phase = BUILDING_CLOCK_ROPE_DESCEND, .anchor = {100, 100}, .work_position = {100, 200}, .platform_id = 0U};
    (void)building_clock_navigation_release_node(&world, &initial.navigation, 0U, 0U);
    building_clock_simulation_t simulation = initial;
    building_clock_simulation_t control = initial;
    control.state.workers[1].capabilities &= (uint16_t)~BUILDING_CLOCK_WORKER_CAN_RIG;
    for (unsigned ms = 0U; ms < 800U; ms += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        (void)building_clock_simulation_step(&control, &world, 50U);
        expect_true(simulation.state.workers[0].position.y == control.state.workers[0].position.y, "optional assistance never changes builder motion or speed");
        expect_true(simulation.state.workers[1].state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY && simulation.state.workers[1].tended_builder_id == 0U,
                    "nearby idle rigger cranks during actual descent");
        expect_true(simulation.state.workers[1].current_job_id == BUILDING_CLOCK_INVALID_ID && simulation.state.used_job_slot_count == 0U, "optional winching owns no job slot or reservation");
    }
    for (uint8_t phase = BUILDING_CLOCK_ROPE_ALIGN; phase <= BUILDING_CLOCK_ROPE_SHIFT; phase++) {
        simulation = initial;
        building_clock_worker_t* builder = &simulation.state.workers[0];
        builder->rope.phase = (building_clock_rope_phase_t)phase;
        if (phase == BUILDING_CLOCK_ROPE_ALIGN) {
            builder->position.y = 100;
        }
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        const bool moved_y = simulation.state.workers[0].position.y != builder->rope.anchor.y && simulation.state.workers[0].rope.moved_vertically;
        const bool winding = simulation.state.workers[1].state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY;
        expect_true(winding == moved_y, "only actual ascent/descent triggers cranking, never preparation, work, horizontal shift or waiting");
    }
    simulation = initial;
    (void)building_clock_simulation_step(&simulation, &world, 50U);
    const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, 1U, BUILDING_CLOCK_WORKER_CAN_INSPECT, 500U);
    uint8_t job;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK, "useful nearby work is submitted while tending");
    (void)building_clock_simulation_step(&simulation, &world, 50U);
    expect_true(simulation.state.workers[1].current_job_id == job && simulation.state.workers[1].state == BUILDING_CLOCK_WORKER_INSPECT &&
                    simulation.state.workers[1].tended_builder_id == BUILDING_CLOCK_INVALID_ID,
                "optional tender yields immediately to useful work without a return trip");
    simulation = initial;
    simulation.state.workers[0].rope.motion_remainder_ms = 0U;
    (void)building_clock_simulation_step(&simulation, &world, 1U);
    expect_true(!simulation.state.workers[0].rope.moved_vertically && simulation.state.workers[1].tended_builder_id == BUILDING_CLOCK_INVALID_ID, "a phase without displacement does not crank");

    add_spawn(&world, 1U);
    expect_true(building_clock_simulation_init(&simulation, &world, 3U) == BUILDING_CLOCK_SIMULATION_OK, "blocked rope fixture initializes");
    simulation.state.workers[0].rope = initial.state.workers[0].rope;
    simulation.state.workers[0].rope.phase = BUILDING_CLOCK_ROPE_ALIGN;
    simulation.state.workers[1].rope = initial.state.workers[0].rope;
    simulation.state.workers[1].rope.phase = BUILDING_CLOCK_ROPE_WORK;
    simulation.state.workers[1].position = (building_clock_point_t){100, 160};
    simulation.state.workers[1].rope.work_position = simulation.state.workers[1].position;
    (void)building_clock_simulation_step(&simulation, &world, 50U);
    expect_true(simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_WAIT, "a real occupied rope lane blocks alignment");
    expect_true(simulation.state.workers[2].tended_builder_id == BUILDING_CLOCK_INVALID_ID && simulation.state.workers[2].state != BUILDING_CLOCK_WORKER_OPERATE_MACHINERY,
                "blocked alignment and stationary suspension never trigger optional winching");
}

static void test_local_station_continuity(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    world.navigation.nodes[1].kind = BUILDING_CLOCK_NAV_NODE_DIGIT_WORK;
    add_spawn(&world, 0U);
    add_spawn(&world, 1U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 20U, 2U);
    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 2U) == BUILDING_CLOCK_SIMULATION_OK, "local station fixture initializes");
    const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, 1U, BUILDING_CLOCK_WORKER_CAN_INSPECT, 150U);
    uint8_t first, second;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &first) == BUILDING_CLOCK_SIMULATION_OK, "first local task is submitted");
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &second) == BUILDING_CLOCK_SIMULATION_OK, "second local task is submitted");
    run_for(&simulation, &world, 150U, 50U);
    expect_true(simulation.state.jobs[first].status == BUILDING_CLOCK_JOB_COMPLETE && simulation.state.jobs[second].status == BUILDING_CLOCK_JOB_PENDING,
                "one useful action finishes while another remains ready at the same exclusive station");
    expect_true(simulation.state.workers[1].current_node_id == 1U && simulation.state.workers[1].route_purpose == BUILDING_CLOCK_WORKER_ROUTE_NONE &&
                    simulation.metrics.edge_reservations_acquired == 0U,
                "local worker does not begin idle egress or dispatch a distant replacement between tasks");
    run_for(&simulation, &world, 50U, 50U);
    expect_true(simulation.state.jobs[second].reserved_worker_id == 1U && simulation.state.workers[0].current_job_id == BUILDING_CLOCK_INVALID_ID,
                "the same local worker immediately takes the next ready task");
    run_for(&simulation, &world, 1000U, 50U);
    expect_true(simulation.state.jobs[second].status == BUILDING_CLOCK_JOB_COMPLETE && simulation.state.workers[1].current_node_id == 0U && all_edge_reservations_clear(&world, &simulation) &&
                    worker_occupancy_is_consistent(&world, &simulation),
                "finished crew still yields the exclusive station and cleans reservations after the last task");
}

static void test_walk_job_completion(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    add_spawn(&world, 0U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 10U, 2U);

    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "walk fixture initializes");
    const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 1U, 0U, 150U);
    uint8_t job_id = BUILDING_CLOCK_INVALID_ID;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &job_id) == BUILDING_CLOCK_SIMULATION_OK, "walk job is added");

    bool saw_walk = false;
    for (uint32_t elapsed = 0U; elapsed < 2000U && simulation.state.jobs[job_id].status != BUILDING_CLOCK_JOB_COMPLETE; elapsed += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        saw_walk |= simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_WALK;
    }

    expect_true(saw_walk, "worker enters walk state");
    expect_true(simulation.state.jobs[job_id].status == BUILDING_CLOCK_JOB_COMPLETE, "walk job completes");
    expect_true(simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_IDLE && simulation.state.workers[0].current_node_id == 1U, "worker finishes idle at target");
    expect_true(all_edge_reservations_clear(&world, &simulation), "completed walk releases edge reservation");
    expect_true(worker_occupancy_is_consistent(&world, &simulation), "completed walk retains only current-node occupancy");
    expect_true(simulation.metrics.jobs_started == 1U && simulation.metrics.jobs_completed == 1U, "walk completion updates metrics");
}

static void test_ladder_multi_edge_and_actions(void) {
    building_clock_world_t world;
    initialize_world(&world, 4U);
    add_spawn(&world, 0U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 5U, 2U);
    add_edge(&world, 1U, 2U, BUILDING_CLOCK_NAV_EDGE_CLIMB, 10U, 1U);
    add_edge(&world, 2U, 3U, BUILDING_CLOCK_NAV_EDGE_WALK, 5U, 2U);

    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "multi-edge fixture initializes");
    building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, 3U, BUILDING_CLOCK_WORKER_CAN_INSPECT, 300U);
    uint8_t inspect_job;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &inspect_job) == BUILDING_CLOCK_SIMULATION_OK, "inspection job is added");

    bool saw_climb = false;
    bool saw_inspect = false;
    for (uint32_t elapsed = 0U; elapsed < 4000U && simulation.state.jobs[inspect_job].status != BUILDING_CLOCK_JOB_COMPLETE; elapsed += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        saw_climb |= simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_CLIMB;
        saw_inspect |= simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_INSPECT;
    }
    expect_true(saw_climb && saw_inspect, "worker traverses ladder and performs inspection");
    expect_true(simulation.state.jobs[inspect_job].status == BUILDING_CLOCK_JOB_COMPLETE && simulation.state.workers[0].current_node_id == 3U, "multi-edge inspection completes at target");

    spec = job_spec(BUILDING_CLOCK_JOB_SECURE_SECTION, 0U, BUILDING_CLOCK_WORKER_CAN_BUILD, 350U);
    uint8_t hammer_job;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &hammer_job) == BUILDING_CLOCK_SIMULATION_OK, "hammer job is added");
    bool saw_hammer = false;
    for (uint32_t elapsed = 0U; elapsed < 4000U && simulation.state.jobs[hammer_job].status != BUILDING_CLOCK_JOB_COMPLETE; elapsed += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        saw_hammer |= simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_HAMMER;
    }
    expect_true(saw_hammer && simulation.state.jobs[hammer_job].status == BUILDING_CLOCK_JOB_COMPLETE, "worker performs bounded hammer action");
    expect_true(simulation.state.workers[0].current_node_id == 0U, "worker returns over multi-edge route");
}

static void prepare_contention_fixture(building_clock_world_t* world, building_clock_simulation_t* simulation, uint8_t* first_job, uint8_t* second_job) {
    initialize_world(world, 2U);
    world->navigation.nodes[0].kind = BUILDING_CLOCK_NAV_NODE_LADDER_BOTTOM;
    world->navigation.nodes[1].kind = BUILDING_CLOCK_NAV_NODE_LADDER_TOP;
    add_spawn(world, 0U);
    add_spawn(world, 1U);
    add_edge(world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_CLIMB, 10U, 1U);
    expect_true(building_clock_simulation_init(simulation, world, 2U) == BUILDING_CLOCK_SIMULATION_OK, "contention fixture initializes");
    simulation->state.workers[0].capabilities = BUILDING_CLOCK_WORKER_CAN_INSPECT;
    simulation->state.workers[1].capabilities = BUILDING_CLOCK_WORKER_CAN_BUILD;
    building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, 1U, BUILDING_CLOCK_WORKER_CAN_INSPECT, 300U);
    expect_true(building_clock_simulation_add_job(simulation, world, &spec, first_job) == BUILDING_CLOCK_SIMULATION_OK, "first contention job is added");
    spec = job_spec(BUILDING_CLOCK_JOB_SECURE_SECTION, 0U, BUILDING_CLOCK_WORKER_CAN_BUILD, 300U);
    expect_true(building_clock_simulation_add_job(simulation, world, &spec, second_job) == BUILDING_CLOCK_SIMULATION_OK, "second contention job is added");
}

static void test_deterministic_contention(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    uint8_t first_job;
    uint8_t second_job;
    prepare_contention_fixture(&world, &simulation, &first_job, &second_job);

    (void)building_clock_simulation_step(&simulation, &world, 50U);
    expect_true(simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_CLIMB, "lower worker ID wins simultaneous constrained edge request");
    expect_true(simulation.state.workers[1].state == BUILDING_CLOCK_WORKER_WAIT, "second worker waits for constrained edge");
    expect_true(building_clock_navigation_edge_owner_mask(&world, &simulation.navigation, 0U) == 1U, "capacity-one edge is owned by worker zero");
    expect_true(building_clock_navigation_node_owner_mask(&world, &simulation.navigation, 1U) == 1U, "winner claims destination while waiting worker yields its departure node");

    run_for(&simulation, &world, 2000U, 50U);
    expect_true(simulation.state.jobs[first_job].status == BUILDING_CLOCK_JOB_COMPLETE && simulation.state.jobs[second_job].status == BUILDING_CLOCK_JOB_COMPLETE,
                "waiting worker progresses after winner releases edge");
    expect_true(simulation.metrics.wait_events > 0U && simulation.metrics.reservation_conflicts > 0U, "contention is recorded");
    expect_true(all_edge_reservations_clear(&world, &simulation) && worker_occupancy_is_consistent(&world, &simulation), "contention completion leaves consistent reservations");
}

static void test_spaced_ladder_following(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    world.navigation.nodes[0].position = (building_clock_point_t){100, 300};
    world.navigation.nodes[1].position = (building_clock_point_t){100, 100};
    add_spawn(&world, 0U);
    add_spawn(&world, 0U);
    add_spawn(&world, 1U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_CLIMB, 200U, BUILDING_CLOCK_MAX_WORKERS);
    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 3U) == BUILDING_CLOCK_SIMULATION_OK, "following fixture initializes");
    simulation.state.workers[0].capabilities = BUILDING_CLOCK_WORKER_CAN_BUILD;
    simulation.state.workers[1].capabilities = BUILDING_CLOCK_WORKER_CAN_BUILD;
    simulation.state.workers[2].capabilities = BUILDING_CLOCK_WORKER_CAN_INSPECT;
    building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 1U, BUILDING_CLOCK_WORKER_CAN_BUILD, 100U);
    uint8_t first, second, opposite;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &first) == BUILDING_CLOCK_SIMULATION_OK, "first follower job added");
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &second) == BUILDING_CLOCK_SIMULATION_OK, "second follower job added");
    spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, 0U, BUILDING_CLOCK_WORKER_CAN_INSPECT, 100U);
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &opposite) == BUILDING_CLOCK_SIMULATION_OK, "opposing job added");
    building_clock_simulation_t replay = simulation;
    bool shared = false, opposing_waited = false;
    uint32_t same_direction_complete = 0U;
    for (uint32_t ms = 50U; ms <= 10000U; ms += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        (void)building_clock_simulation_step(&replay, &world, 50U);
        expect_true(memcmp(&simulation, &replay, sizeof(simulation)) == 0, "following and direction admission replay identically");
        const building_clock_worker_t* a = &simulation.state.workers[0];
        const building_clock_worker_t* b = &simulation.state.workers[1];
        if (a->reserved_edge_id == 0U && b->reserved_edge_id == 0U) {
            shared = true;
            const int distance = a->position.y > b->position.y ? a->position.y - b->position.y : b->position.y - a->position.y;
            expect_true(distance >= (int)BUILDING_CLOCK_LADDER_SPACING, "simultaneous climbers retain body clearance");
            expect_true(simulation.state.workers[2].reserved_edge_id != 0U, "opposing traffic cannot enter an occupied ladder");
        }
        opposing_waited |= simulation.state.workers[2].state == BUILDING_CLOCK_WORKER_WAIT;
        if (same_direction_complete == 0U && simulation.state.jobs[first].status == BUILDING_CLOCK_JOB_COMPLETE && simulation.state.jobs[second].status == BUILDING_CLOCK_JOB_COMPLETE) {
            same_direction_complete = ms;
        }
    }
    expect_true(shared && opposing_waited, "followers share the ladder while opposing traffic waits");
    expect_true(same_direction_complete > 4000U && same_direction_complete < 5000U, "two four-second climbs finish with physical headway rather than serial eight-second travel");
    expect_true(simulation.state.jobs[opposite].status == BUILDING_CLOCK_JOB_COMPLETE && all_edge_reservations_clear(&world, &simulation),
                "opposing worker eventually traverses and releases the ladder");
}

static void test_cancellation_and_slot_reuse(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    add_spawn(&world, 0U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 100U, 1U);

    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "cancellation fixture initializes");
    building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 1U, 0U, 100U);
    uint8_t job_id;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &job_id) == BUILDING_CLOCK_SIMULATION_OK, "cancellable job is added");
    (void)building_clock_simulation_step(&simulation, &world, 50U);
    expect_true(simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_WALK, "worker is moving before cancellation");
    expect_true(building_clock_simulation_cancel_job(&simulation, &world, job_id) == BUILDING_CLOCK_SIMULATION_OK, "moving job cancels");
    expect_true(simulation.state.jobs[job_id].status == BUILDING_CLOCK_JOB_CANCELLED && simulation.state.workers[0].current_job_id == BUILDING_CLOCK_INVALID_ID,
                "cancellation clears worker reference");
    expect_true(all_edge_reservations_clear(&world, &simulation) && worker_occupancy_is_consistent(&world, &simulation), "movement cancellation cleans reservations");

    expect_true(building_clock_simulation_recycle_job(&simulation, job_id) == BUILDING_CLOCK_SIMULATION_OK, "cancelled job slot recycles");
    uint8_t reused_job_id = BUILDING_CLOCK_INVALID_ID;
    spec.target_node_id = 0U;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &reused_job_id) == BUILDING_CLOCK_SIMULATION_OK && reused_job_id == job_id, "first free stable job slot is reused");
    expect_true(simulation.state.workers[0].current_job_id == BUILDING_CLOCK_INVALID_ID, "slot reuse does not recreate stale worker reference");
    run_for(&simulation, &world, 500U, 50U);
    expect_true(simulation.state.jobs[reused_job_id].status == BUILDING_CLOCK_JOB_COMPLETE, "reused job slot completes normally");

    building_clock_simulation_t waiting_simulation;
    uint8_t first_job;
    uint8_t waiting_job;
    prepare_contention_fixture(&world, &waiting_simulation, &first_job, &waiting_job);
    (void)building_clock_simulation_step(&waiting_simulation, &world, 50U);
    expect_true(waiting_simulation.state.workers[1].state == BUILDING_CLOCK_WORKER_WAIT, "second cancellation fixture worker is waiting");
    expect_true(building_clock_simulation_cancel_job(&waiting_simulation, &world, waiting_job) == BUILDING_CLOCK_SIMULATION_OK, "waiting job cancels");
    expect_true(waiting_simulation.state.workers[1].state == BUILDING_CLOCK_WORKER_IDLE && waiting_simulation.state.workers[1].current_job_id == BUILDING_CLOCK_INVALID_ID,
                "waiting cancellation returns worker to idle");
    expect_true(building_clock_navigation_edge_owner_mask(&world, &waiting_simulation.navigation, 0U) == 1U, "waiting cancellation does not disturb current edge owner");
    expect_true(worker_occupancy_is_consistent(&world, &waiting_simulation), "waiting cancellation leaves node occupancy consistent");
}

static void test_deterministic_replay_and_step_bound(void) {
    building_clock_world_t world;
    building_clock_simulation_t first;
    building_clock_simulation_t second;
    uint8_t first_job_a;
    uint8_t first_job_b;
    uint8_t second_job_a;
    uint8_t second_job_b;
    prepare_contention_fixture(&world, &first, &first_job_a, &first_job_b);
    prepare_contention_fixture(&world, &second, &second_job_a, &second_job_b);
    expect_true(first_job_a == second_job_a && first_job_b == second_job_b, "replay fixtures use identical job slots");

    const uint32_t steps[] = {17U, 33U, 50U, 100U, 25U, 75U, 50U, 200U, 50U, 400U};
    for (uint8_t index = 0U; index < sizeof(steps) / sizeof(steps[0]); index++) {
        (void)building_clock_simulation_step(&first, &world, steps[index]);
        (void)building_clock_simulation_step(&second, &world, steps[index]);
        expect_true(memcmp(&first, &second, sizeof(first)) == 0, "identical elapsed-time sequence produces identical semantic state");
    }

    const uint64_t before = first.state.elapsed_ms;
    const building_clock_simulation_step_result_t result = building_clock_simulation_step(&first, &world, BUILDING_CLOCK_SIMULATION_MAX_STEP_MS + 5000U);
    expect_true(result.status == BUILDING_CLOCK_SIMULATION_DELTA_CLAMPED && result.processed_ms == BUILDING_CLOCK_SIMULATION_MAX_STEP_MS, "large elapsed-time request is explicitly bounded");
    expect_true(result.unconsumed_ms == 5000U, "bounded step explicitly reports every unconsumed millisecond");
    expect_true(first.state.elapsed_ms == before + BUILDING_CLOCK_SIMULATION_MAX_STEP_MS, "bounded step advances only processed elapsed time");

    uint32_t backlog_ms = result.unconsumed_ms;
    uint32_t resubmitted_ms = 0U;
    while (backlog_ms > 0U) {
        const building_clock_simulation_step_result_t backlog_result = building_clock_simulation_step(&first, &world, backlog_ms);
        resubmitted_ms += backlog_result.processed_ms;
        backlog_ms = backlog_result.unconsumed_ms;
    }
    expect_true(resubmitted_ms == 5000U && first.state.elapsed_ms == before + 6000U, "caller can deterministically resubmit the complete elapsed-time backlog");
}

static void test_machinery_route_is_not_assigned(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    add_spawn(&world, 0U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_RIDE_LIFT, 10U, 2U);

    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "machinery-only fixture initializes");
    const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 1U, 0U, 100U);
    uint8_t job_id;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &job_id) == BUILDING_CLOCK_SIMULATION_OK, "machinery-only target job is added");
    const building_clock_route_request_t topology_request = {
        .start_node_id = 0U,
        .destination_node_id = 1U,
        .allow_temporary_connections = false,
        .carries_large_load = false,
        .allow_machinery_edges = true,
    };
    building_clock_route_t topology_route;
    expect_true(building_clock_find_route(&world, &simulation.navigation, &topology_request, &topology_route) == BUILDING_CLOCK_ROUTE_OK,
                "machinery-only destination remains topologically reachable when machinery planning is allowed");
    run_for(&simulation, &world, 500U, 50U);

    expect_true(simulation.state.jobs[job_id].status == BUILDING_CLOCK_JOB_PENDING, "job remains pending when only an unimplemented machinery traversal reaches it");
    expect_true(simulation.state.workers[0].state == BUILDING_CLOCK_WORKER_IDLE && simulation.state.workers[0].current_job_id == BUILDING_CLOCK_INVALID_ID,
                "worker is not assigned a route it cannot execute");
    expect_true(simulation.metrics.jobs_started == 0U && simulation.metrics.route_failures > 0U, "machinery-only topology is distinguished from runtime traversability");
}

static void test_active_hazard_blocks_ordinary_route(void) {
    building_clock_world_t world;
    initialize_world(&world, 2U);
    world.navigation.nodes[0].position = (building_clock_point_t){.x = 0, .y = 50};
    world.navigation.nodes[1].position = (building_clock_point_t){.x = 100, .y = 50};
    add_spawn(&world, 0U);
    add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 10U, 2U);

    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "hazard-route fixture initializes");
    simulation.state.hazard_count = 1U;
    simulation.state.hazards[0] = (building_clock_hazard_t){
        .kind = BUILDING_CLOCK_HAZARD_DIGIT_COLLAPSE,
        .area = {.x = 40, .y = 40, .width = 20U, .height = 20U},
    };
    const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_PATROL, 1U, 0U, 100U);
    uint8_t job_id;
    expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &job_id) == BUILDING_CLOCK_SIMULATION_OK, "job beyond active hazard is accepted as pending work");
    run_for(&simulation, &world, 500U, 50U);

    expect_true(simulation.state.jobs[job_id].status == BUILDING_CLOCK_JOB_PENDING && simulation.metrics.jobs_started == 0U, "ordinary worker is not assigned a route crossing an active hazard");
    simulation.state.hazard_count = 0;
    run_for(&simulation, &world, 1000U, 50U);
    expect_true(simulation.state.jobs[job_id].status == BUILDING_CLOCK_JOB_COMPLETE, "a later assignment scan sees removed hazard rather than a stale cached rejection");
}

static void test_dispatch_cost_cache_capacity(void) {
    building_clock_world_t world;
    initialize_world(&world, 12);
    add_spawn(&world, 0);
    add_spawn(&world, 10);
    add_spawn(&world, 11);
    for (uint8_t node = 1; node <= 9U; node++)
        add_edge(&world, 0, node, BUILDING_CLOCK_NAV_EDGE_WALK, 1, 3);
    add_edge(&world, 10, 0, BUILDING_CLOCK_NAV_EDGE_WALK, 100, 3);
    add_edge(&world, 11, 0, BUILDING_CLOCK_NAV_EDGE_WALK, 100, 3);
    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 3) == BUILDING_CLOCK_SIMULATION_OK, "dispatch-cache capacity fixture initializes");
    uint8_t last_job = BUILDING_CLOCK_INVALID_ID;
    /* Two comparisons for each of nine destinations exceed the sixteen-entry
     * local cache. Duplicate destinations also exercise primary-route reuse. */
    for (uint8_t i = 0; i < 12U; i++) {
        building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, i < 3U ? 1U : (uint8_t)(i - 2U), 0, 100);
        spec.priority = i == 11U ? 200 : 10;
        expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, &last_job) == BUILDING_CLOCK_SIMULATION_OK, "dispatch comparison job is queued");
    }
    run_for(&simulation, &world, 50, 50);
    expect_true(simulation.state.workers[0].current_job_id == last_job, "cache saturation does not omit the last high-priority candidate");
    expect_true(simulation.state.workers[0].route_node_ids[1] == 9, "winning full route remains correct after repeated pickup targets");
}

static void test_platform_dispatch_rejoin(void) {
    for (unsigned maintenance = 0U; maintenance < 3U; maintenance++) {
        building_clock_world_t world;
        initialize_world(&world, 3U);
        world.navigation.nodes[1].position.x = 100;
        world.navigation.nodes[2].position = (building_clock_point_t){100, 200};
        world.platform_count = 2U;
        world.platforms[0] = (building_clock_platform_t){.x_start = 0, .x_end = 120, .surface_y = 100};
        world.platforms[1] = (building_clock_platform_t){.x_start = 80, .x_end = 120, .surface_y = 200};
        add_spawn(&world, 0U);
        add_edge(&world, 0U, 1U, BUILDING_CLOCK_NAV_EDGE_WALK, 100U, 2U);
        add_edge(&world, 1U, 2U, BUILDING_CLOCK_NAV_EDGE_CLIMB, 100U, 2U);
        building_clock_simulation_t s;
        expect_true(building_clock_simulation_init(&s, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "platform-rejoin fixture initializes");
        building_clock_worker_t* worker = &s.state.workers[0];
        worker->position.x = 80;
        worker->platform_activity_position = worker->position;
        worker->platform_activity_phase = BUILDING_CLOCK_PLATFORM_REST;
        if (maintenance != 0U) {
            worker->site_activity = BUILDING_CLOCK_UPKEEP_TEA;
            worker->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
            worker->site_station_id = 0U;
        }
        if (maintenance == 2U) {
            s.state.hazard_count = 1U;
            s.state.hazards[0].area = (building_clock_rect_t){90, 90, 5, 20};
        }
        const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, 2U, 0U, 100U);
        uint8_t job;
        expect_true(building_clock_simulation_add_job(&s, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK, "job beyond old local-upkeep radius is queued");
        for (unsigned tick = 0U; tick < 5U; tick++) {
            const building_clock_point_t before = worker->position;
            run_for(&s, &world, 50U, 50U);
            expect_true(worker->position.y == 100 && abs(worker->position.x - before.x) <= 5, "interrupted worker walks physically to the new anchor without teleporting");
        }
        if (maintenance == 2U) {
            expect_true(s.state.jobs[job].status == BUILDING_CLOCK_JOB_PENDING && worker->current_node_id == 0U && worker->position.x == 80 && worker->site_activity == BUILDING_CLOCK_UPKEEP_TEA,
                        "unsafe rejoin does not claim work, move the anchor or interrupt maintenance");
            continue;
        }
        expect_true(s.state.jobs[job].reserved_worker_id == 0U && worker->site_activity == BUILDING_CLOCK_UPKEEP_NONE && worker->current_node_id == 1U,
                    "rest/maintenance yields to useful work and rejoins the nearby existing node");
        expect_true(worker->route_node_ids[0] == 1U && worker->route_node_ids[1] == 2U && worker->route_edge_count == 1U, "new route does not retrace the old girder anchor");
        expect_true(building_clock_navigation_node_owner_mask(&world, &s.navigation, 0U) == 0U, "old anchor reservation is released");
        run_for(&s, &world, 4000U, 50U);
        expect_true(s.state.jobs[job].status == BUILDING_CLOCK_JOB_COMPLETE && all_edge_reservations_clear(&world, &s) && worker_occupancy_is_consistent(&world, &s),
                    "rejoined work completes with clean reservations");
    }
}

static void test_dispatch_drunk_eta(void) {
    /* A nominally nearer drunk worker must not block a faster sober worker.
     * Conversely, climbing and intoxication expiring en route remain normal. */
    for (unsigned mode = 0U; mode < 5U; mode++) {
        building_clock_world_t world;
        initialize_world(&world, 3U);
        add_spawn(&world, 0U);
        add_spawn(&world, 1U);
        if (mode == 4U)
            add_spawn(&world, 1U); /* Shared endpoint, different drunkenness. */
        add_edge(&world, 0U, 2U, BUILDING_CLOCK_NAV_EDGE_WALK, 100U, 2U);
        add_edge(&world, 1U, 2U, mode == 2U ? BUILDING_CLOCK_NAV_EDGE_CLIMB : BUILDING_CLOCK_NAV_EDGE_WALK, mode == 2U ? 10U : 50U, 2U);
        building_clock_simulation_t s;
        expect_true(building_clock_simulation_init(&s, &world, mode == 4U ? 3U : 2U) == BUILDING_CLOCK_SIMULATION_OK, "dispatch-ETA fixture initializes");
        s.state.workers[1].drunk_until_ms = mode == 0U ? 0U : mode == 3U ? 125U : 8000U;
        const building_clock_simple_job_spec_t spec = job_spec(BUILDING_CLOCK_JOB_INSPECT, 2U, 0U, 100U);
        uint8_t job;
        expect_true(building_clock_simulation_add_job(&s, &world, &spec, &job) == BUILDING_CLOCK_SIMULATION_OK, "ETA fixture queues work");
        run_for(&s, &world, 50U, 50U);
        expect_true(s.state.jobs[job].reserved_worker_id == (mode == 4U ? 2U : mode == 1U ? 0U : 1U), "dispatch compares individual walking ETA, without slowing climbing or ignoring expiry");
    }
}

static uint8_t append_generated_targets(const building_clock_world_t* world, uint8_t targets[BUILDING_CLOCK_MAX_JOBS]) {
    uint8_t count = 0U;
    targets[count++] = world->depots[0].access_node_id;
    for (uint8_t staging = 0U; staging < world->staging_area_count && count < BUILDING_CLOCK_MAX_JOBS; staging++) {
        targets[count++] = world->staging_areas[staging].access_node_id;
    }
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT && count < BUILDING_CLOCK_MAX_JOBS; digit++) {
        for (uint8_t access = 0U; access < world->digit_work_areas[digit].access_count; access++) {
            if (world->digit_work_areas[digit].access[access].kind == BUILDING_CLOCK_DIGIT_ACCESS_LOWER) {
                targets[count++] = world->digit_work_areas[digit].access[access].nav_node_id;
                break;
            }
        }
    }
    for (uint8_t crane = 0U; crane < world->crane_count && count < BUILDING_CLOCK_MAX_JOBS; crane++) {
        targets[count++] = world->cranes[crane].operator_node_id;
    }
    for (uint8_t lift = 0U; lift < world->lift_count && count < BUILDING_CLOCK_MAX_JOBS; lift++) {
        targets[count++] = world->lifts[lift].operator_node_id;
    }
    return count;
}

static void add_generated_jobs(building_clock_simulation_t* simulation, const building_clock_world_t* world, const uint8_t* targets, uint8_t target_count, uint32_t* created_jobs) {
    for (uint8_t target = 0U; target < target_count; target++) {
        const building_clock_job_kind_t kind = target % 3U == 0U ? BUILDING_CLOCK_JOB_PATROL : (target % 3U == 1U ? BUILDING_CLOCK_JOB_INSPECT : BUILDING_CLOCK_JOB_SECURE_SECTION);
        const uint16_t capability = kind == BUILDING_CLOCK_JOB_INSPECT ? BUILDING_CLOCK_WORKER_CAN_INSPECT : (kind == BUILDING_CLOCK_JOB_SECURE_SECTION ? BUILDING_CLOCK_WORKER_CAN_BUILD : 0U);
        const building_clock_simple_job_spec_t spec = job_spec(kind, targets[target], capability, 250U + (uint32_t)(target % 3U) * 100U);
        if (building_clock_simulation_add_job(simulation, world, &spec, NULL) == BUILDING_CLOCK_SIMULATION_OK) {
            (*created_jobs)++;
        }
    }
}

static void test_generated_world_integration(void) {
    uint32_t total_jobs = 0U;
    uint32_t total_completed = 0U;
    uint32_t total_waits = 0U;
    uint32_t total_route_failures = 0U;

    for (uint32_t index = 0U; index < GENERATED_WORLD_COUNT; index++) {
        const uint64_t root_seed = UINT64_C(0x1f83d9abfb41bd6b) + UINT64_C(0x9e3779b97f4a7c15) * index;
        building_clock_world_t world;
        const building_clock_world_selection_result_t selection = building_clock_select_world(&world, root_seed, BUILDING_CLOCK_GENERATOR_VERSION);
        expect_true(selection.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || selection.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK, "generated integration world is accepted");
        building_clock_simulation_t simulation;
        expect_true(building_clock_simulation_init(&simulation, &world, 4U) == BUILDING_CLOCK_SIMULATION_OK, "generated integration simulation initializes");
        uint8_t targets[BUILDING_CLOCK_MAX_JOBS];
        const uint8_t target_count = append_generated_targets(&world, targets);
        uint32_t created = 0U;
        add_generated_jobs(&simulation, &world, targets, target_count, &created);
        run_for(&simulation, &world, GENERATED_RUN_MS, 100U);

        expect_true(simulation.metrics.jobs_completed == created, "generated-world jobs all complete");
        expect_true(simulation.metrics.jobs_cancelled == 0U, "generated-world jobs are not cancelled");
        expect_true(simulation.metrics.route_failures == 0U, "generated-world jobs have valid walk/climb routes");
        expect_true(all_edge_reservations_clear(&world, &simulation), "generated-world run leaves no edge reservations");
        expect_true(worker_occupancy_is_consistent(&world, &simulation), "generated-world run leaves consistent node occupancy");
        total_jobs += created;
        total_completed += simulation.metrics.jobs_completed;
        total_waits += simulation.metrics.wait_events;
        total_route_failures += simulation.metrics.route_failures;
    }

    printf("Generated simulation batch: %u worlds, %" PRIu32 "/%" PRIu32 " jobs completed, %" PRIu32 " waits, %" PRIu32 " route failures\n", GENERATED_WORLD_COUNT, total_completed, total_jobs,
           total_waits, total_route_failures);
}

static void recycle_terminal_jobs(building_clock_simulation_t* simulation) {
    for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
        if (simulation->state.jobs[job].status == BUILDING_CLOCK_JOB_COMPLETE || simulation->state.jobs[job].status == BUILDING_CLOCK_JOB_CANCELLED) {
            expect_true(building_clock_simulation_recycle_job(simulation, job) == BUILDING_CLOCK_SIMULATION_OK, "long-run terminal job recycles");
        }
    }
}

static void test_long_run(void) {
    building_clock_world_t world;
    const building_clock_world_selection_result_t selection = building_clock_select_world(&world, UINT64_C(0x5be0cd19137e2179), BUILDING_CLOCK_GENERATOR_VERSION);
    expect_true(selection.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || selection.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK, "long-run world is accepted");
    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK, "long-run simulation initializes");
    uint8_t targets[BUILDING_CLOCK_MAX_JOBS];
    const uint8_t target_count = append_generated_targets(&world, targets);
    uint32_t created_jobs = 0U;

    for (uint32_t elapsed = 0U; elapsed < LONG_RUN_MS; elapsed += 100U) {
        recycle_terminal_jobs(&simulation);
        if (elapsed < LONG_RUN_FEED_MS) {
            while (simulation.state.used_job_slot_count < 12U) {
                const uint8_t target_index = (uint8_t)(created_jobs % target_count);
                const building_clock_job_kind_t kind = created_jobs % 3U == 0U ? BUILDING_CLOCK_JOB_PATROL : (created_jobs % 3U == 1U ? BUILDING_CLOCK_JOB_INSPECT : BUILDING_CLOCK_JOB_SECURE_SECTION);
                const uint16_t capability = kind == BUILDING_CLOCK_JOB_INSPECT ? BUILDING_CLOCK_WORKER_CAN_INSPECT : (kind == BUILDING_CLOCK_JOB_SECURE_SECTION ? BUILDING_CLOCK_WORKER_CAN_BUILD : 0U);
                const building_clock_simple_job_spec_t spec = job_spec(kind, targets[target_index], capability, 300U);
                expect_true(building_clock_simulation_add_job(&simulation, &world, &spec, NULL) == BUILDING_CLOCK_SIMULATION_OK, "long-run job is added");
                created_jobs++;
            }
        }
        (void)building_clock_simulation_step(&simulation, &world, 100U);
    }
    recycle_terminal_jobs(&simulation);

    expect_true(simulation.state.used_job_slot_count == 0U, "long-run jobs drain without stalls");
    expect_true(simulation.metrics.jobs_completed == created_jobs, "long-run completes every created job");
    expect_true(simulation.metrics.jobs_cancelled == 0U && simulation.metrics.route_failures == 0U, "long-run has no cancellations or route failures");
    expect_true(all_edge_reservations_clear(&world, &simulation), "long-run leaves no edge reservations");
    expect_true(worker_occupancy_is_consistent(&world, &simulation), "long-run leaves consistent node occupancy");
    for (uint8_t worker = 0U; worker < simulation.state.worker_count; worker++) {
        expect_true(simulation.state.workers[worker].current_job_id == BUILDING_CLOCK_INVALID_ID && simulation.state.workers[worker].state == BUILDING_CLOCK_WORKER_IDLE,
                    "long-run workers drain to idle without stale jobs");
    }

    printf("Long run: %u ms, %" PRIu32 " jobs completed, %" PRIu32 " waits, %" PRIu32 " conflicts, peak %u active workers\n", LONG_RUN_MS, simulation.metrics.jobs_completed,
           simulation.metrics.wait_events, simulation.metrics.reservation_conflicts, simulation.metrics.peak_active_workers);
    printf("  reservations acquired: %" PRIu32 " edges, %" PRIu32 " nodes; route failures: %" PRIu32 "; recycled slots: %" PRIu32 "\n", simulation.metrics.edge_reservations_acquired,
           simulation.metrics.node_reservations_acquired, simulation.metrics.route_failures, simulation.metrics.jobs_recycled);
}

int main(void) {
    test_drunk_walk_speed();
    test_drinking_opportunities();
    test_break_spacing_and_cart_interruption();
    test_loaded_cart_delivery();
    test_optional_rope_tending();
    test_local_station_continuity();
    test_walk_job_completion();
    test_ladder_multi_edge_and_actions();
    test_deterministic_contention();
    test_spaced_ladder_following();
    test_cancellation_and_slot_reuse();
    test_deterministic_replay_and_step_bound();
    test_machinery_route_is_not_assigned();
    test_active_hazard_blocks_ordinary_route();
    test_dispatch_cost_cache_capacity();
    test_platform_dispatch_rejoin();
    test_dispatch_drunk_eta();
    test_generated_world_integration();
    test_long_run();

    printf("Simulation memory: %zu bytes/worker, %zu bytes/job, %zu bytes semantic state, %zu bytes total context\n", sizeof(building_clock_worker_t), sizeof(building_clock_job_t),
           sizeof(building_clock_simulation_state_t), sizeof(building_clock_simulation_t));

    if (failures != 0U) {
        fprintf(stderr, "%u Building Clock simulation test(s) failed\n", failures);
        return 1;
    }
    puts("Building Clock simulation tests passed");
    return 0;
}
