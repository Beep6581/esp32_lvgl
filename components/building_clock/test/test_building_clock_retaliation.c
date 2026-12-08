#include "building_clock_accidents.h"
#include "building_clock_scene.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#error "Retaliation tests require assertions"
#endif

static building_clock_world_t world;
static building_clock_simulation_t s, replay;

static void initialize(uint8_t workers) {
    assert(building_clock_simulation_init(&s, &world, workers) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_accidents_set_interval(&s, 0U));
    building_clock_incident_policy_t p = s.incident_policy;
    p.balance_interval_ms = 0U;
    p.bottle_edge_fall_per_mille = 0U;
    p.retaliation_per_mille = 1000U;
    assert(building_clock_incidents_set_policy(&s, &p));
}

static void fixture(void) {
    memset(&world, 0, sizeof(world));
    world.date_band.y = 420;
    world.platform_count = 1U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 20, .x_end = 400, .surface_y = 100};
    world.navigation.node_count = 4U;
    world.navigation.edge_count = 3U;
    static const int16_t xs[] = {20, 100, 120, 400};
    for (uint8_t id = 0U; id < 4U; id++) {
        world.navigation.nodes[id] = (building_clock_nav_node_t){.kind = BUILDING_CLOCK_NAV_NODE_PLATFORM_ENDPOINT, .position = {xs[id], 100}};
        if (id < 3U)
            world.navigation.edges[id] = (building_clock_nav_edge_t){.from_node_id = id,
                                                                     .to_node_id = (uint8_t)(id + 1U),
                                                                     .kind = BUILDING_CLOCK_NAV_EDGE_WALK,
                                                                     .source_kind = BUILDING_CLOCK_NAV_SOURCE_PLATFORM,
                                                                     .source_id = 0U,
                                                                     .traversal_cost = (uint16_t)(xs[id + 1U] - xs[id]),
                                                                     .capacity = BUILDING_CLOCK_MAX_WORKERS,
                                                                     .flags = BUILDING_CLOCK_NAV_EDGE_BIDIRECTIONAL,
                                                                     .temp_attachment_set_id = BUILDING_CLOCK_INVALID_ID};
    }
    world.worker_spawn_count = 2U;
    for (uint8_t id = 0U; id < 2U; id++)
        world.worker_spawns[id] = (building_clock_worker_spawn_t){.nav_node_id = (uint8_t)(id + 1U), .position = world.navigation.nodes[id + 1U].position};
    initialize(2U);
    s.state.bottle_throws[0] = (building_clock_bottle_throw_t){.elapsed_ms = 1U, .origin = s.state.workers[0].position, .direction = -1};
    replay = s;
}

static void step(uint32_t ms) {
    for (uint32_t t = 0U; t < ms; t += 50U) {
        assert(building_clock_simulation_step(&s, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(building_clock_simulation_step(&replay, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(memcmp(&s, &replay, sizeof(s)) == 0);
        building_clock_scene_snapshot_t scene;
        assert(building_clock_scene_capture(&world, &s, &scene) == BUILDING_CLOCK_SCENE_OK);
    }
}

static void complete(void) {
    fixture();
    step(500U);
    assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_RECOVER);
    assert(s.state.retaliation.attacker_id == 1U && s.state.retaliation.thrower_id == 0U);
    assert(s.state.retaliation.repetitions >= 7U && s.state.retaliation.repetitions <= 21U);
    bool approached = false, struck = false;
    for (unsigned t = 0U; t < 300U; t++) {
        step(50U);
        approached |= s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_APPROACH;
        if (s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_STRIKE) {
            struck = true;
            const int dx = s.state.workers[0].position.x - s.state.workers[1].position.x;
            assert(dx >= -16 && dx <= 16 && (dx <= -10 || dx >= 10));
        }
    }
    assert(approached && struck && s.state.retaliation.completed == 1U);
    assert(s.state.accident.deaths == 1U && s.state.accident.replacements == 1U);
    assert(s.state.accident.cause == BUILDING_CLOCK_DEATH_RETALIATION);
    assert(s.state.workers[0].incarnation == 1U && s.state.workers[1].incarnation == 0U);
    for (uint8_t id = 0U; id < 2U; id++)
        assert(s.state.workers[id].route_purpose != BUILDING_CLOCK_WORKER_ROUTE_RETALIATION);
    puts("Real head hit -> recovery -> physical approach -> repeated strikes -> one death and physical replacement; replay exact");
}

static void committed_workers(void) {
    fixture();
    const building_clock_point_t original = s.state.workers[0].position;
    const building_clock_simple_job_spec_t work = {.kind = BUILDING_CLOCK_JOB_INSPECT, .priority = 40U, .target_node_id = 1U, .action_duration_ms = 10000U};
    uint8_t current, queued;
    assert(building_clock_simulation_add_job(&s, &world, &work, &current) == BUILDING_CLOCK_SIMULATION_OK);
    replay = s;
    step(500U); /* The original thrower was inspecting when the head hit landed. */
    assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_RECOVER);
    assert(s.state.jobs[current].status == BUILDING_CLOCK_JOB_CANCELLED);
    assert(building_clock_retaliation_claims_worker(&s, 0U) && building_clock_retaliation_claims_worker(&s, 1U));
    assert(memcmp(&original, &s.state.workers[0].position, sizeof(original)) == 0);
    assert(s.state.workers[0].state == BUILDING_CLOCK_WORKER_WATCH && s.state.workers[0].facing == BUILDING_CLOCK_FACING_RIGHT);
    assert(building_clock_simulation_add_job(&s, &world, &work, &queued) == BUILDING_CLOCK_SIMULATION_OK);
    replay = s;
    step(1000U);
    assert(s.state.jobs[queued].status == BUILDING_CLOCK_JOB_PENDING && s.state.jobs[queued].reserved_worker_id == BUILDING_CLOCK_INVALID_ID);
    step(12000U);
    assert(s.state.retaliation.completed == 1U && s.state.accident.replacements == 1U);
    assert(s.state.jobs[queued].status != BUILDING_CLOCK_JOB_PENDING); /* Normal work resumes. */
    assert(!building_clock_retaliation_claims_worker(&s, 0U) && !building_clock_retaliation_claims_worker(&s, 1U));

    fixture();
    step(500U);
    s.state.workers[0].carried_load_id = 0U;
    s.state.loads[0].status = BUILDING_CLOCK_LOAD_CARRIED;
    s.state.loads[0].carrier_worker_id = 0U;
    s.state.used_load_slot_count = 1U;
    const building_clock_point_t loaded_position = s.state.workers[0].position;
    building_clock_retaliation_step(&s, &world, 50U);
    assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_RECOVER);
    assert(s.state.workers[0].carried_load_id == 0U && s.state.loads[0].carrier_worker_id == 0U);
    assert(memcmp(&loaded_position, &s.state.workers[0].position, sizeof(loaded_position)) == 0);
    /* A real delivery may safely release its payload; the pending grievance
     * must then proceed without waiting for another random head-hit roll. */
    s.state.loads[0].status = BUILDING_CLOCK_LOAD_STAGED;
    s.state.loads[0].carrier_worker_id = BUILDING_CLOCK_INVALID_ID;
    s.state.workers[0].carried_load_id = BUILDING_CLOCK_INVALID_ID;
    replay = s;
    step(12000U);
    assert(s.state.retaliation.completed == 1U && s.state.accident.replacements == 1U);
    assert(s.state.loads[0].status == BUILDING_CLOCK_LOAD_STAGED && s.state.loads[0].carrier_worker_id == BUILDING_CLOCK_INVALID_ID);
    puts("Accepted intent cancels safe ordinary work, blocks redispatch, faces the attacker, waits for cargo, then resumes normal work; replay exact");
}

static void endpoint_meetings(void) {
    for (unsigned test = 0U; test < 5U; test++) {
        fixture();
        step(500U); /* A real head hit has already accepted the intention. */
        assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_RECOVER);
        const uint8_t node = test % 2U == 0U ? 0U : 3U;
        for (uint8_t id = 0U; id < 2U; id++) {
            building_clock_navigation_release_owner(&s.navigation, id);
            s.state.workers[id].current_node_id = node;
            s.state.workers[id].position = world.navigation.nodes[node].position;
            assert(building_clock_navigation_reserve_node(&world, &s.navigation, node, id) == BUILDING_CLOCK_RESERVATION_ACQUIRED);
        }
        if (test >= 2U) {
            s.state.workers[0].position.x += node == 0U ? 8 : -8;
            s.state.workers[1].position.x += node == 0U ? 12 : -12;
        }
        if (test == 4U)
            world.platforms[0].x_end = 52; /* Just enough room for both workers. */
        replay = s;
        bool struck = false;
        for (unsigned tick = 0U; tick < 300U && s.state.retaliation.completed == 0U; tick++) {
            const building_clock_point_t before[] = {s.state.workers[0].position, s.state.workers[1].position};
            step(50U);
            for (uint8_t id = 0U; id < 2U; id++) {
                if (s.state.workers[id].presence != BUILDING_CLOCK_WORKER_PRESENT)
                    continue;
                const building_clock_point_t p = s.state.workers[id].position;
                assert(p.x >= world.platforms[0].x_start && p.x <= world.platforms[0].x_end && p.y == 100);
                assert(p.x - before[id].x <= 5 && before[id].x - p.x <= 5); /* Walk, never snap to the meeting. */
            }
            if (s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_STRIKE) {
                struck = true;
                const int dx = s.state.workers[0].position.x - s.state.workers[1].position.x;
                assert(dx == 16 || dx == -16);
                for (uint8_t id = 0U; id < 2U; id++)
                    assert(s.state.workers[id].position.x >= world.platforms[0].x_start + 8 && s.state.workers[id].position.x <= world.platforms[0].x_end - 8);
            }
        }
        if (!struck || s.state.retaliation.completed != 1U || s.state.retaliation.cancelled != 0U)
            fprintf(stderr, "Endpoint case %u: phase=%u completed=%u cancelled=%u workers=%d/%u,%d/%u\n", test, s.state.retaliation.phase, s.state.retaliation.completed, s.state.retaliation.cancelled,
                    s.state.workers[0].position.x, s.state.workers[0].platform_activity_phase, s.state.workers[1].position.x, s.state.workers[1].platform_activity_phase);
        assert(struck && s.state.retaliation.completed == 1U && s.state.retaliation.cancelled == 0U);
    }
    puts("Endpoint/shared-node and tight-platform meetings walk both original workers to separate inset positions; replay exact");
}

static void unrelated_afterlife(void) {
    fixture();
    world.worker_spawn_count = 3U;
    world.worker_spawns[2] = (building_clock_worker_spawn_t){.nav_node_id = 2U, .position = world.navigation.nodes[2].position};
    initialize(3U);
    s.state.bottle_throws[0] = (building_clock_bottle_throw_t){.elapsed_ms = 1U, .origin = s.state.workers[0].position, .direction = -1};
    /* A third worker has already died. Keep their real replacement/departure
     * running while the other two receive and remember the genuine head hit. */
    s.state.workers[2].presence = BUILDING_CLOCK_WORKER_ABSENT;
    building_clock_navigation_release_owner(&s.navigation, 2U);
    s.state.accident = (building_clock_accident_t){.phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH,
                                                   .worker_id = 2U,
                                                   .entry_node_id = BUILDING_CLOCK_INVALID_ID,
                                                   .impact = {20, 100},
                                                   .impact_left = 20,
                                                   .impact_right = 400,
                                                   .heaven = true,
                                                   .started = 1U,
                                                   .deaths = 1U};
    replay = s;
    step(500U);
    assert(s.state.retaliation.started == 1U && s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_RECOVER);
    assert(building_clock_retaliation_claims_worker(&s, 0U) && building_clock_retaliation_claims_worker(&s, 1U));
    const building_clock_simulation_t pending = s;
    for (unsigned tick = 0U; tick < 600U && s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_RECOVER; tick++) {
        if (s.state.accident.phase != BUILDING_CLOCK_ACCIDENT_IDLE)
            assert(s.state.accident.worker_id == 2U && s.state.accident.deaths == 1U);
        step(50U);
    }
    assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_ANGRY && s.state.accident.phase == BUILDING_CLOCK_ACCIDENT_IDLE);
    assert(s.state.accident.replacements == 1U && s.state.workers[2].incarnation == 1U);
    step(15000U);
    assert(s.state.retaliation.completed == 1U && s.state.retaliation.cancelled == 0U);
    assert(s.state.accident.deaths == 2U && s.state.accident.replacements == 2U);
    assert(s.state.workers[0].incarnation == 1U && s.state.workers[1].incarnation == 0U);
    for (unsigned test = 0U; test < 2U; test++) {
        s = pending;
        if (test == 0U)
            s.state.workers[0].incarnation++;
        else {
            s.state.hazard_count = 1U;
            s.state.hazards[0].area = (building_clock_rect_t){90, 75, 50, 40};
        }
        replay = s;
        building_clock_retaliation_step(&s, &world, 50U);
        building_clock_retaliation_step(&replay, &world, 50U);
        assert(memcmp(&s, &replay, sizeof(s)) == 0);
        assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_IDLE && s.state.retaliation.cancelled == 1U);
        assert(s.state.accident.worker_id == 2U && s.state.accident.deaths == 1U && s.state.accident.phase == BUILDING_CLOCK_ACCIDENT_AFTERMATH);
        assert(!building_clock_retaliation_claims_worker(&s, 0U) && !building_clock_retaliation_claims_worker(&s, 1U));
    }
    puts("Real head hit remembered through unrelated afterlife; original replacement finishes before the second death; replay exact");
}

static void cancellations(void) {
    for (unsigned test = 0U; test < 5U; test++) {
        fixture();
        step(500U);
        if (test == 0U)
            s.state.workers[0].incarnation++; /* Never attack a replacement. */
        else if (test == 1U) {
            s.state.hazard_count = 1U;
            s.state.hazards[0].area = (building_clock_rect_t){90, 75, 50, 40};
        } else if (test == 2U) {
            s.state.workers[0].carried_load_id = 0U;
            s.state.loads[0].status = BUILDING_CLOCK_LOAD_CARRIED;
            s.state.loads[0].carrier_worker_id = 0U;
        } else if (test == 3U) {
            s.state.retaliation.started_ms = 0U;
            s.state.elapsed_ms = BUILDING_CLOCK_RETALIATION_TIMEOUT_MS + 1U;
        } else {
            for (unsigned tries = 0U; tries < 600U && s.state.retaliation.phase != BUILDING_CLOCK_RETALIATION_STRIKE; tries++)
                step(50U);
            assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_STRIKE);
            s.state.hazard_count = 1U;
            s.state.hazards[0].area = (building_clock_rect_t){90, 75, 50, 40};
        }
        replay = s;
        if (test == 2U) {
            /* Busy recovery waits for the real thrower rather than attacking
             * a replacement or stealing their material. */
            building_clock_retaliation_step(&s, &world, 50U);
            assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_RECOVER && s.state.retaliation.cancelled == 0U);
            s.state.elapsed_ms = BUILDING_CLOCK_RETALIATION_TIMEOUT_MS + 1000U;
            replay = s;
        }
        building_clock_retaliation_step(&s, &world, 50U);
        building_clock_retaliation_step(&replay, &world, 50U);
        assert(memcmp(&s, &replay, sizeof(s)) == 0);
        assert(s.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_IDLE && s.state.retaliation.cancelled == 1U && s.state.accident.deaths == 0U);
        if (test == 2U)
            assert(s.state.workers[0].carried_load_id == 0U && s.state.loads[0].carrier_worker_id == 0U);
    }
    fixture();
    s.state.bottle_throws[0].thrower_incarnation = 1U; /* Old bottle, reused source slot. */
    replay = s;
    step(4000U);
    assert(s.state.retaliation.started == 0U && s.state.balance_events.head_hits == 1U);
    fixture();
    s.incident_policy.retaliation_per_mille = 0U;
    replay = s;
    step(4000U);
    assert(s.state.retaliation.started == 0U);
    fixture();
    world.platform_count = 2U;
    world.platforms[1] = (building_clock_platform_t){.x_start = 120, .x_end = 200, .surface_y = 90};
    s.state.workers[1].position = (building_clock_point_t){130, 90};
    replay = s;
    step(4000U);
    assert(s.state.bottle_throws[0].hit_kind == BUILDING_CLOCK_BALANCE_BOTTLE_BODY && s.state.retaliation.started == 0U);
    puts("Replacement identity, disabled policy, cargo, preparation, active-strike interruption and timeout cancellation passed");
}

static void ladder_route(bool interrupt) {
    fixture();
    world.platform_count = 2U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 20, .x_end = 110, .surface_y = 100};
    world.platforms[1] = (building_clock_platform_t){.x_start = 20, .x_end = 400, .surface_y = 160};
    world.ladder_count = 1U;
    world.ladders[0] = (building_clock_ladder_t){.x = 40, .top_y = 100, .bottom_y = 160};
    static const building_clock_point_t points[] = {{20, 100}, {40, 100}, {86, 100}, {110, 100}, {40, 160}, {136, 160}, {400, 160}};
    static const uint8_t from[] = {0, 1, 2, 1, 4, 5}, to[] = {1, 2, 3, 4, 5, 6};
    world.navigation.node_count = 7U;
    world.navigation.edge_count = 6U;
    for (uint8_t id = 0U; id < 7U; id++)
        world.navigation.nodes[id] = (building_clock_nav_node_t){.kind = BUILDING_CLOCK_NAV_NODE_PLATFORM_ENDPOINT, .position = points[id]};
    for (uint8_t id = 0U; id < 6U; id++)
        world.navigation.edges[id] = (building_clock_nav_edge_t){.from_node_id = from[id],
                                                                 .to_node_id = to[id],
                                                                 .kind = id == 3U ? BUILDING_CLOCK_NAV_EDGE_CLIMB : BUILDING_CLOCK_NAV_EDGE_WALK,
                                                                 .source_kind = id == 3U ? BUILDING_CLOCK_NAV_SOURCE_LADDER : BUILDING_CLOCK_NAV_SOURCE_PLATFORM,
                                                                 .source_id = id >= 4U ? 1U : 0U,
                                                                 .capacity = id == 3U ? 1U : BUILDING_CLOCK_MAX_WORKERS,
                                                                 .flags = BUILDING_CLOCK_NAV_EDGE_BIDIRECTIONAL,
                                                                 .traversal_cost = 50U,
                                                                 .temp_attachment_set_id = BUILDING_CLOCK_INVALID_ID};
    for (uint8_t id = 0U; id < 2U; id++) {
        const uint8_t node = id == 0U ? 2U : 5U;
        world.worker_spawns[id] = (building_clock_worker_spawn_t){.nav_node_id = node, .position = points[node]};
    }
    initialize(2U);
    /* Initial in-flight snapshot: the original thrower has already walked
     * 14 units away from the edge during the first half-second of the throw. */
    s.state.elapsed_ms = 500U;
    s.state.bottle_throws[0] = (building_clock_bottle_throw_t){.elapsed_ms = 1U, .origin = {100, 100}, .direction = -1};
    replay = s;
    bool climbed = false;
    for (unsigned t = 0U; t < 600U; t++) {
        step(50U);
        if (s.state.workers[1].reserved_edge_id == 3U) {
            climbed = true;
            if (interrupt) {
                s.state.hazard_count = 1U;
                s.state.hazards[0].area = (building_clock_rect_t){20, 90, 40, 90};
                replay = s;
                building_clock_retaliation_step(&s, &world, 50U);
                building_clock_retaliation_step(&replay, &world, 50U);
                assert(s.state.retaliation.cancelled == 1U);
                s.state.hazard_count = replay.state.hazard_count = 0U;
                interrupt = false;
            }
        }
    }
    assert(climbed);
    assert(s.navigation.edge_owner_masks[3] == 0U);
    assert(s.state.retaliation.completed + s.state.retaliation.cancelled == 1U);
    printf("Real lower-platform head hit: ladder approach, %s, reservation cleanup and replay passed\n", s.state.retaliation.completed != 0U ? "death/replacement" : "mid-climb cancellation");
}

int main(void) {
    complete();
    committed_workers();
    endpoint_meetings();
    unrelated_afterlife();
    cancellations();
    ladder_route(false);
    ladder_route(true);
    printf("Sizes: retaliation=%zu bottle=%zu state=%zu simulation=%zu snapshot=%zu\n", sizeof(building_clock_retaliation_t), sizeof(building_clock_bottle_throw_t),
           sizeof(building_clock_simulation_state_t), sizeof(building_clock_simulation_t), sizeof(building_clock_scene_snapshot_t));
    return 0;
}
