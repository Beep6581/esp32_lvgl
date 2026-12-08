#include "building_clock_events.h"
#include "building_clock_upkeep.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#error "Event tests require assertions"
#endif

static building_clock_world_t world;
static building_clock_simulation_t s;

static void fixture(void) {
    memset(&world, 0, sizeof(world));
    world.platform_count = 1U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 20, .x_end = 300, .surface_y = 100};
    world.navigation.node_count = 2U;
    world.worker_spawn_count = 2U;
    for (unsigned id = 0U; id < 2U; id++) {
        const building_clock_point_t point = {(int16_t)(60 + id * 60), 100};
        world.navigation.nodes[id] = (building_clock_nav_node_t){.kind = BUILDING_CLOCK_NAV_NODE_PLATFORM_ENDPOINT, .position = point};
        world.worker_spawns[id] = (building_clock_worker_spawn_t){.position = point, .nav_node_id = (uint8_t)id};
    }
    assert(building_clock_simulation_init(&s, &world, 2U) == BUILDING_CLOCK_SIMULATION_OK);
    s.state.clock_initialized = true;
    for (unsigned kind = 0U; kind < BUILDING_CLOCK_EVENT_COUNT; kind++)
        s.incidental_due_ms[kind] = UINT64_MAX;
}

static void admissions(void) {
    fixture();
    s.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE] = 0U;
    assert(building_clock_ambient_advance(&s, &world, 0U, 50U));
    assert(building_clock_ambient_advance(&s, &world, 1U, 50U));
    assert(s.incidental_started[BUILDING_CLOCK_EVENT_BOTTLE] == 1U);
    assert(s.state.workers[0].state == BUILDING_CLOCK_WORKER_DRINK);
    assert(s.state.workers[1].state != BUILDING_CLOCK_WORKER_DRINK);
    assert(s.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE] >= 5625U && s.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE] <= 9375U);
    const uint64_t deadline = s.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE];
    for (unsigned step = 1U; step < 80U; step++)
        assert(building_clock_ambient_advance(&s, &world, 0U, 50U));
    assert(s.incidental_completed[BUILDING_CLOCK_EVENT_BOTTLE] == 1U && s.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE] == deadline);
    s.incidental_due_ms[BUILDING_CLOCK_EVENT_SMOKE] = 0U;
    assert(building_clock_ambient_advance(&s, &world, 0U, 50U));
    s.state.workers[0].current_job_id = 0U;
    assert(!building_clock_ambient_advance(&s, &world, 0U, 50U));
    assert(s.incidental_cancelled[BUILDING_CLOCK_EVENT_SMOKE] == 1U && s.state.workers[0].incidental_kind == 0U);
}

static void local_safety(void) {
    fixture();
    world.digit_work_areas[3].work_halo = (building_clock_rect_t){250, 160, 50, 180};
    s.state.digits[3].lifecycle = BUILDING_CLOCK_DIGIT_STRUCTURE;
    const building_clock_point_t free = {60, 100}, front = {270, 100};
    assert(building_clock_incidental_path_safe(&s, &world, 0U, free, free));
    assert(!building_clock_incidental_path_safe(&s, &world, 0U, front, front));
    assert(building_clock_incident_path_safe(&s, &world, 0U, front, front)); /* A roof is not itself a collapse hazard. */
    s.state.hazard_count = 1U;
    s.state.hazards[0].area = (building_clock_rect_t){90, 90, 20, 20};
    assert(!building_clock_incidental_path_safe(&s, &world, 0U, free, (building_clock_point_t){130, 100}));
    assert(!building_clock_incident_path_safe(&s, &world, 0U, free, (building_clock_point_t){130, 100}));
    s.state.preparation.active = true;
    s.state.preparation.positioned_worker_mask = 1U;
    assert(!building_clock_incidental_path_safe(&s, &world, 0U, free, free));
    s.incidental_due_ms[BUILDING_CLOCK_EVENT_BOTTLE] = 0U;
    const building_clock_simulation_t before = s;
    assert(!building_clock_ambient_advance(&s, &world, 0U, 50U));
    assert(memcmp(&s, &before, sizeof(s)) == 0); /* No roll/backlog consumed while unsafe. */
}

static void fair_upkeep(void) {
    fixture();
    s.state.elapsed_ms = 1000U;
    s.state.workers[0].behavior_timer_ms = s.state.workers[1].behavior_timer_ms = 1000U;
    s.incidental_due_ms[BUILDING_CLOCK_EVENT_PLAN] = 0U;
    s.incidental_due_ms[BUILDING_CLOCK_EVENT_TEA] = 500U;
    assert(building_clock_upkeep_start(&s, &world, 0U));
    assert(s.state.workers[0].site_activity == BUILDING_CLOCK_UPKEEP_PLAN && s.state.workers[1].site_activity == BUILDING_CLOCK_UPKEEP_PLAN);
    assert(s.incidental_started[BUILDING_CLOCK_EVENT_PLAN] == 1U && s.incidental_started[BUILDING_CLOCK_EVENT_TEA] == 0U);
    const building_clock_point_t a = s.state.workers[0].position, b = s.state.workers[1].position;
    building_clock_upkeep_interrupt(&s, &world, 0U);
    assert(s.incidental_cancelled[BUILDING_CLOCK_EVENT_PLAN] == 1U);
    assert(s.state.upkeep[0].owner_worker_id == BUILDING_CLOCK_INVALID_ID);
    assert(s.state.workers[0].site_activity == BUILDING_CLOCK_UPKEEP_NONE && s.state.workers[1].site_activity == BUILDING_CLOCK_UPKEEP_NONE);
    assert(memcmp(&a, &s.state.workers[0].position, sizeof(a)) == 0 && memcmp(&b, &s.state.workers[1].position, sizeof(b)) == 0);
}

int main(void) {
    admissions();
    local_safety();
    fair_upkeep();
    puts("Screen-wide admission, local construction safety, fair paired upkeep and cancellation passed");
    return 0;
}
