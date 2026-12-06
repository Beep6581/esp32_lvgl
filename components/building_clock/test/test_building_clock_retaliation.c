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

static void initialize(void) {
    assert(building_clock_simulation_init(&s, &world, 2U) == BUILDING_CLOCK_SIMULATION_OK);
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
    static const int16_t xs[] = {20, 100, 130, 400};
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
    initialize();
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

static void cancellations(void) {
    for (unsigned test = 0U; test < 5U; test++) {
        fixture();
        step(500U);
        if (test == 0U)
            s.state.workers[0].incarnation++; /* Never attack a replacement. */
        else if (test == 1U)
            s.state.preparation.active = true;
        else if (test == 2U) {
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
            s.state.preparation.active = true;
        }
        replay = s;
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
    s.state.workers[1].position.y = 90;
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
    static const building_clock_point_t points[] = {{20, 100}, {40, 100}, {86, 100}, {110, 100}, {40, 160}, {140, 160}, {400, 160}};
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
    initialize();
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
                s.state.preparation.active = true;
                replay = s;
                building_clock_retaliation_step(&s, &world, 50U);
                building_clock_retaliation_step(&replay, &world, 50U);
                assert(s.state.retaliation.cancelled == 1U);
                s.state.preparation.active = replay.state.preparation.active = false;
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
    cancellations();
    ladder_route(false);
    ladder_route(true);
    printf("Sizes: retaliation=%zu bottle=%zu state=%zu simulation=%zu snapshot=%zu\n", sizeof(building_clock_retaliation_t), sizeof(building_clock_bottle_throw_t),
           sizeof(building_clock_simulation_state_t), sizeof(building_clock_simulation_t), sizeof(building_clock_scene_snapshot_t));
    return 0;
}
