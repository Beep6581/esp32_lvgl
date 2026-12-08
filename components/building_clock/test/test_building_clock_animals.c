#include "building_clock_animals.h"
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
#error "Animal tests require assertions"
#endif

static building_clock_world_t world;
static building_clock_simulation_t simulation, replay, builders_only;

static void check_chase_clearance(const building_clock_animal_story_t* s) {
    if (getenv("BUILDERS_ANIMAL_TRACE") != NULL)
        printf("contact-trace ms=%u phase=%u m=%d,%d jump=%u side=%d pause=%u route=%u/%u node=%u c=%d,%d jump=%u side=%d pause=%u route=%u/%u node=%u\n", s->elapsed_ms, s->phase, s->mouse.position.x,
               s->mouse.position.y, s->mouse.jump_elapsed_ms, s->mouse.jump_side, s->mouse.pause_ms, s->mouse.route_index, s->mouse.route_edge_count, s->mouse.node_id, s->cat.position.x,
               s->cat.position.y, s->cat.jump_elapsed_ms, s->cat.jump_side, s->cat.pause_ms, s->cat.route_index, s->cat.route_edge_count, s->cat.node_id);
    if (s->phase < BUILDING_CLOCK_ANIMALS_CHASE_MOUSE || !s->mouse.visible || !s->cat.visible || s->mouse.pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP || s->cat.pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP)
        return;
    const building_clock_point_t m = building_clock_animal_jump_offset(&s->mouse), c = building_clock_animal_jump_offset(&s->cat);
    const int dx = s->mouse.position.x + m.x - s->cat.position.x - c.x;
    const int dy = s->mouse.position.y + m.y - s->cat.position.y - c.y;
    /* Raised ears, tails and paws may graze while passing a junction. The
     * torsos must never merge; actual order reversals below require full
     * silhouette clearance, not just a narrow body test. */
    if (abs(dx) < 10 && dy > -10 && dy < 8) {
        fprintf(stderr, "Animal contact: ms=%u phase=%u base=%d,%d / %d,%d jumps=%u,%u offset=%d,%d / %d,%d\n", s->elapsed_ms, s->phase, s->mouse.position.x, s->mouse.position.y, s->cat.position.x,
                s->cat.position.y, s->mouse.jump_elapsed_ms, s->cat.jump_elapsed_ms, m.x, m.y, c.x, c.y);
        assert(false);
    }
}

static void check_crossing(const building_clock_animal_t previous[2], const building_clock_animal_story_t* s) {
    if (s->phase < BUILDING_CLOCK_ANIMALS_CHASE_MOUSE || !previous[0].visible || !previous[1].visible || !s->mouse.visible || !s->cat.visible || s->mouse.pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP ||
        s->cat.pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP)
        return;
    const int old_x = previous[0].position.x - previous[1].position.x, old_y = previous[0].position.y - previous[1].position.y;
    const int x = s->mouse.position.x - s->cat.position.x, y = s->mouse.position.y - s->cat.position.y;
    const bool floor_crossing = abs(old_y) <= 2 && abs(y) <= 2 && old_x != 0 && x * old_x <= 0;
    const bool ladder_crossing = abs(old_x) <= 2 && abs(x) <= 2 && old_y != 0 && y * old_y <= 0;
    if (!floor_crossing && !ladder_crossing)
        return;
    const building_clock_point_t m = building_clock_animal_jump_offset(&s->mouse), c = building_clock_animal_jump_offset(&s->cat);
    const int dx = x + m.x - c.x, dy = y + m.y - c.y;
    const int cat_height = s->cat.pose == BUILDING_CLOCK_ANIMAL_CLIMB && s->cat.jump_elapsed_ms == 0U ? 18 : 15;
    const int mouse_height = s->mouse.pose == BUILDING_CLOCK_ANIMAL_CLIMB && s->mouse.jump_elapsed_ms == 0U ? s->mouse_enlarged ? 19 : 11 : s->mouse_enlarged ? 13 : 10;
    if (!(abs(dx) >= 16 || dy <= -cat_height || dy >= mouse_height)) {
        fprintf(stderr, "Uncleared crossing: ms=%u phase=%u dx=%d dy=%d old=%d,%d jumps=%u,%u\n", s->elapsed_ms, s->phase, dx, dy, old_x, old_y, s->mouse.jump_elapsed_ms, s->cat.jump_elapsed_ms);
        assert(false);
    }
}

static void setup(uint64_t seed) {
    const building_clock_world_selection_result_t selected = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
}

static void same_builders(void) {
    building_clock_simulation_t a = simulation, b = builders_only;
    memset(&a.state.animals, 0, sizeof(a.state.animals));
    memset(&b.state.animals, 0, sizeof(b.state.animals));
    memset(&a.animal_random, 0, sizeof(a.animal_random));
    memset(&b.animal_random, 0, sizeof(b.animal_random));
    a.animals_enabled = b.animals_enabled = false;
    assert(memcmp(&a, &b, sizeof(a)) == 0);
}

static void check_actor(const building_clock_animal_t* a) {
    assert(a->route_index <= a->route_edge_count && a->route_edge_count <= BUILDING_CLOCK_MAX_ANIMAL_ROUTE_EDGES);
    if (!a->visible || a->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP)
        return;
    assert(a->node_id < world.navigation.node_count);
    bool on_geometry = false;
    for (uint8_t id = 0U; id < world.platform_count; id++) {
        const building_clock_platform_t* p = &world.platforms[id];
        on_geometry |= a->position.y == p->surface_y && a->position.x >= p->x_start && a->position.x <= p->x_end;
    }
    for (uint8_t id = 0U; id < world.ladder_count; id++) {
        const building_clock_ladder_t* l = &world.ladders[id];
        on_geometry |= a->position.x == l->x && a->position.y >= l->top_y && a->position.y <= l->bottom_y;
    }
    assert(on_geometry);
    for (uint8_t id = 0U; id < a->route_edge_count; id++) {
        assert(a->route_edge_ids[id] < world.navigation.edge_count);
        const building_clock_nav_edge_t* e = &world.navigation.edges[a->route_edge_ids[id]];
        assert(e->kind == BUILDING_CLOCK_NAV_EDGE_WALK || e->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB);
        assert((e->flags & BUILDING_CLOCK_NAV_EDGE_REQUIRES_TEMP_STRUCTURE) == 0U);
    }
}

static void step_all(void) {
    const building_clock_animal_t previous[2] = {simulation.state.animals.mouse, simulation.state.animals.cat};
    assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_step(&replay, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_step(&builders_only, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
    assert(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
    check_actor(&simulation.state.animals.mouse);
    check_actor(&simulation.state.animals.cat);
    check_chase_clearance(&simulation.state.animals);
    check_crossing(previous, &simulation.state.animals);
    const building_clock_animal_t* current[2] = {&simulation.state.animals.mouse, &simulation.state.animals.cat};
    for (unsigned id = 0U; id < 2U; id++) {
        if (previous[id].visible && current[id]->visible) {
            const int distance = abs(previous[id].position.x - current[id]->position.x) + abs(previous[id].position.y - current[id]->position.y);
            assert(distance <= 24); /* Includes running leaps; no position snaps. */
        }
    }
}

static void test_batch(unsigned roots) {
    uint32_t minimum = UINT32_MAX, maximum = 0U, sum = 0U, max_queries = 0U;
    unsigned families = 0U, ladder_min = UINT16_MAX, meal_gap_minimum = UINT16_MAX;
    for (unsigned root = 0U; root < roots; root++) {
        const uint64_t seed = UINT64_C(0x6a09e667f3bcc909) + UINT64_C(0x9e3779b97f4a7c15) * root;
        setup(seed);
        families |= 1U << world.topology_family;
        builders_only = simulation;
        builders_only.animals_enabled = false;
        assert(building_clock_animals_trigger(&simulation, &world));
        replay = simulation;
        const building_clock_point_t cheese = simulation.state.animals.cheese_position;
        const uint8_t dropper = simulation.state.animals.dropper_worker_id;
        assert(dropper < simulation.state.worker_count && cheese.y == simulation.state.workers[dropper].position.y);
        assert(abs(cheese.x - simulation.state.workers[dropper].position.x) >= 22);
        unsigned phases = 1U;
        uint32_t eating_started_ms = 0U;
        const clock_t started = clock();
        for (uint32_t ms = 0U; ms < 240000U && simulation.state.animals.phase != BUILDING_CLOCK_ANIMALS_DORMANT; ms += 50U) {
            if (ms % 60000U == 0U && root % 4U != 0U) {
                const uint8_t hour = root % 4U == 3U ? 0U : 15U;
                const uint8_t minute = (uint8_t)(ms / 60000U);
                assert(building_clock_simulation_set_time(&simulation, &world, hour, minute) == BUILDING_CLOCK_SIMULATION_OK);
                assert(building_clock_simulation_set_time(&replay, &world, hour, minute) == BUILDING_CLOCK_SIMULATION_OK);
                assert(building_clock_simulation_set_time(&builders_only, &world, hour, minute) == BUILDING_CLOCK_SIMULATION_OK);
            }
            const building_clock_animal_story_phase_t previous_phase = simulation.state.animals.phase;
            step_all();
            const building_clock_animal_story_t* s = &simulation.state.animals;
            if (root == 0U && s->phase != previous_phase)
                printf("story ms=%u phase=%u mouse=%d,%d cat=%d,%d cheese=%u giant=%u\n", s->elapsed_ms, s->phase, s->mouse.position.x, s->mouse.position.y, s->cat.position.x, s->cat.position.y,
                       s->cheese_present, s->mouse_enlarged);
            phases |= 1U << s->phase;
            if (s->phase == BUILDING_CLOCK_ANIMALS_EAT) {
                if (previous_phase != s->phase)
                    eating_started_ms = s->elapsed_ms;
                const unsigned gap = (unsigned)(abs(s->mouse.position.x - s->cat.position.x) + abs(s->mouse.position.y - s->cat.position.y));
                meal_gap_minimum = gap < meal_gap_minimum ? gap : meal_gap_minimum;
            }
            if (s->phase == BUILDING_CLOCK_ANIMALS_TRANSFORM && previous_phase == BUILDING_CLOCK_ANIMALS_EAT)
                assert(s->elapsed_ms - eating_started_ms == 1200U);
            if (previous_phase < BUILDING_CLOCK_ANIMALS_EXPLORE)
                assert(s->elapsed_ms <= 10000U);
            if (s->phase != previous_phase) {
                building_clock_scene_snapshot_t snapshot;
                const building_clock_simulation_t before = simulation;
                assert(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK);
                assert(memcmp(&snapshot.state.animals, s, sizeof(*s)) == 0);
                assert(memcmp(&simulation, &before, sizeof(before)) == 0);
            }
            assert(memcmp(&cheese, &s->cheese_position, sizeof(cheese)) == 0);
            if (s->phase >= BUILDING_CLOCK_ANIMALS_TRANSFORM)
                assert(!s->cheese_present);
            if (s->phase >= BUILDING_CLOCK_ANIMALS_STARTLED)
                assert(s->mouse_enlarged);
            if (ms % 1000U == 0U)
                same_builders();
        }
        const building_clock_animal_story_t* s = &simulation.state.animals;
        if (s->sequences_completed != 1U) {
            fprintf(stderr, "Unfinished root=%u phase=%u time=%u mouse=%d,%d cat=%d,%d waypoints=%u,%u routes=%u,%u failures=%u\n", root, s->phase, s->elapsed_ms, s->mouse.position.x,
                    s->mouse.position.y, s->cat.position.x, s->cat.position.y, s->mouse.waypoint, s->cat.waypoint, s->mouse.route_index, s->cat.route_index, s->route_failures);
        }
        assert(s->sequences_completed == 1U && phases == 4095U && s->animals_exited == 2U && s->route_failures == 0U);
        assert(!s->cheese_present && !s->cat.visible && !s->mouse.visible);
        assert(s->mouse.route_index == s->mouse.route_edge_count && s->cat.route_index == s->cat.route_edge_count);
        assert(s->ladders_used >= 2U && s->routes_planned < 100U);
        same_builders();
        const uint32_t duration = s->elapsed_ms;
        minimum = duration < minimum ? duration : minimum;
        maximum = duration > maximum ? duration : maximum;
        sum += duration;
        max_queries = s->routes_planned > max_queries ? s->routes_planned : max_queries;
        ladder_min = s->ladders_used < ladder_min ? s->ladders_used : ladder_min;
        printf("animal root=%u seed=%016" PRIx64 " family=%u ms=%u queries=%u climbs=%u jumps=%u,%u cpu=%.3f\n", root, seed, world.topology_family, duration, s->routes_planned, s->ladders_used,
               s->mouse_jumps, s->cat_jumps, (double)(clock() - started) / CLOCKS_PER_SEC);
    }
    printf("Animal batch: %u roots, families=%u duration=%u..%u mean=%u ms max-queries=%u min-climbs=%u; replay and builders byte-identical\n", roots, families, minimum, maximum, sum / roots,
           max_queries, ladder_min);
    printf("Minimum cat distance during eating: %u design units; every meal takes 1200 ms without waiting for the cat\n", meal_gap_minimum);
}

static void test_passing_jump(bool cat_flees, bool ladder, bool overtaking) {
    memset(&world, 0, sizeof(world));
    memset(&simulation, 0, sizeof(simulation));
    world.navigation.node_count = 2U;
    world.navigation.edge_count = 1U;
    world.navigation.nodes[0].position = ladder ? (building_clock_point_t){240, 80} : (building_clock_point_t){80, 320};
    world.navigation.nodes[1].position = ladder ? (building_clock_point_t){240, 400} : (building_clock_point_t){400, 320};
    world.navigation.edges[0] = (building_clock_nav_edge_t){.from_node_id = 0U, .to_node_id = 1U, .kind = ladder ? BUILDING_CLOCK_NAV_EDGE_CLIMB : BUILDING_CLOCK_NAV_EDGE_WALK};
    building_clock_animal_story_t* s = &simulation.state.animals;
    s->phase = cat_flees ? BUILDING_CLOCK_ANIMALS_CHASE_CAT : BUILDING_CLOCK_ANIMALS_CHASE_MOUSE;
    s->mouse_enlarged = cat_flees;
    building_clock_animal_t* fleeing = cat_flees ? &s->cat : &s->mouse;
    building_clock_animal_t* pursuing = cat_flees ? &s->mouse : &s->cat;
    const uint16_t fleeing_unit = ladder ? cat_flees ? 9U : 12U : cat_flees ? 6U : 7U;
    const uint16_t pursuing_unit = ladder ? cat_flees ? 10U : 14U : cat_flees ? 7U : 8U;
    *fleeing = (building_clock_animal_t){.position = ladder ? (building_clock_point_t){240, 260} : (building_clock_point_t){160, 320},
                                         .node_id = ladder ? 1U : 0U,
                                         .route_edge_count = 1U,
                                         .edge_duration_ms = (uint16_t)(320U * fleeing_unit),
                                         .edge_elapsed_ms = (uint16_t)((ladder ? 140U : 80U) * fleeing_unit),
                                         .visible = true};
    *pursuing = (building_clock_animal_t){.position = ladder ? (building_clock_point_t){240, overtaking ? 232 : 200} : (building_clock_point_t){overtaking ? 188 : 220, 320},
                                          .node_id = overtaking ? fleeing->node_id
                                                     : ladder   ? 0U
                                                                : 1U,
                                          .route_edge_count = 1U,
                                          .edge_duration_ms = (uint16_t)(320U * pursuing_unit),
                                          .edge_elapsed_ms = (uint16_t)((ladder       ? overtaking ? 168U : 120U
                                                                         : overtaking ? 108U
                                                                                      : 180U) *
                                                                        pursuing_unit),
                                          .visible = true};
    bool crossed = false;
    int maximum_height = 0;
    for (unsigned step = 0U; step < (ladder ? 26U : 20U); step++) {
        const building_clock_animal_t previous[2] = {s->mouse, s->cat};
        building_clock_animals_step(&simulation, &world, 50U);
        check_chase_clearance(s);
        check_crossing(previous, s);
        const building_clock_point_t jump = building_clock_animal_jump_offset(fleeing);
        const int clearance = ladder ? abs(jump.x) : -jump.y;
        maximum_height = clearance > maximum_height ? clearance : maximum_height;
        crossed |= ladder ? fleeing->position.y < pursuing->position.y : fleeing->position.x > pursuing->position.x;
        assert(pursuing->jump_elapsed_ms == 0U);
        if (step == 5U && fleeing->jump_elapsed_ms != 0U) {
            building_clock_simulation_t cancelled = simulation;
            building_clock_animals_cancel(&cancelled);
            assert(cancelled.state.animals.mouse.jump_elapsed_ms == 0U && cancelled.state.animals.cat.jump_elapsed_ms == 0U);
            assert(!cancelled.state.animals.mouse.visible && !cancelled.state.animals.cat.visible);
        }
    }
    assert(crossed && maximum_height >= (ladder ? 27 : 35) && fleeing->jump_elapsed_ms == 0U);
    assert((cat_flees ? s->cat_jumps : s->mouse_jumps) == 1U);
}

static void test_eating_does_not_wait_for_cat(void) {
    setup(UINT64_C(0x6a09e667f3bcc909));
    assert(building_clock_animals_trigger(&simulation, &world));
    building_clock_animal_story_t* s = &simulation.state.animals;
    s->phase = BUILDING_CLOCK_ANIMALS_EAT;
    s->mouse.visible = s->cat.visible = true;
    s->mouse.position = s->cheese_position;
    s->mouse.pose = BUILDING_CLOCK_ANIMAL_EAT;
    s->cat.pause_ms = 30000U;
    for (unsigned step = 0U; step < 24U; step++)
        building_clock_animals_step(&simulation, &world, 50U);
    assert(s->phase == BUILDING_CLOCK_ANIMALS_TRANSFORM && !s->cheese_present && s->cat.pause_ms > 28000U);
}

static void test_ladder_landing(bool cat_flees) {
    memset(&world, 0, sizeof(world));
    memset(&simulation, 0, sizeof(simulation));
    world.platform_count = 1U;
    world.platforms[0] = (building_clock_platform_t){.x_start = 10, .x_end = 100, .surface_y = 108};
    world.navigation.node_count = 2U;
    world.navigation.nodes[0].position = (building_clock_point_t){33, 108};
    world.navigation.nodes[1].position = (building_clock_point_t){33, 320};
    world.navigation.edge_count = 1U;
    world.navigation.edges[0] = (building_clock_nav_edge_t){.from_node_id = 0U, .to_node_id = 1U, .kind = BUILDING_CLOCK_NAV_EDGE_CLIMB};
    building_clock_animal_story_t* s = &simulation.state.animals;
    s->phase = cat_flees ? BUILDING_CLOCK_ANIMALS_CHASE_CAT : BUILDING_CLOCK_ANIMALS_CHASE_MOUSE;
    s->mouse_enlarged = cat_flees;
    building_clock_animal_t* fleeing = cat_flees ? &s->cat : &s->mouse;
    building_clock_animal_t* pursuing = cat_flees ? &s->mouse : &s->cat;
    *fleeing = (building_clock_animal_t){.position = {33, 108}, .node_id = 0U, .route_edge_count = 1U, .jump_elapsed_ms = 751U, .jump_duration_ms = 800U, .visible = true};
    const uint16_t unit = cat_flees ? 10U : 14U;
    *pursuing = (building_clock_animal_t){.position = {33, 121}, .route_edge_count = 1U, .edge_duration_ms = (uint16_t)(212U * unit), .edge_elapsed_ms = (uint16_t)(13U * unit), .visible = true};
    replay = simulation;
    for (unsigned step = 0U; step < 12U; step++) {
        const building_clock_animal_t previous[2] = {s->mouse, s->cat};
        building_clock_animals_step(&simulation, &world, 50U);
        building_clock_animals_step(&replay, &world, 50U);
        assert(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
        check_chase_clearance(s);
        check_crossing(previous, s);
        if (step == 0U)
            assert(fleeing->position.y == 108 && fleeing->jump_elapsed_ms == 0U);
    }
    assert(fleeing->position.y > 108);
}

static void test_cancel_and_repeat(void) {
    for (unsigned target = BUILDING_CLOCK_ANIMALS_DROP; target <= BUILDING_CLOCK_ANIMALS_EXIT; target++) {
        setup(UINT64_C(0x6a09e667f3bcc909));
        assert(building_clock_animals_trigger(&simulation, &world));
        const building_clock_simulation_t before = simulation;
        assert(!building_clock_animals_trigger(&simulation, &world));
        assert(memcmp(&before, &simulation, sizeof(before)) == 0);
        while ((unsigned)simulation.state.animals.phase != target && simulation.state.animals.elapsed_ms < 240000U)
            assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert((unsigned)simulation.state.animals.phase == target);
        building_clock_animals_cancel(&simulation);
        assert(simulation.state.animals.phase == BUILDING_CLOCK_ANIMALS_DORMANT && !simulation.state.animals.cheese_present);
        assert(!simulation.state.animals.mouse.visible && !simulation.state.animals.cat.visible);
        assert(simulation.state.animals.mouse.route_edge_count == 0U && simulation.state.animals.cat.route_edge_count == 0U);
    }
    setup(UINT64_C(0x6a09e667f3bcc909));
    for (unsigned sequence = 0U; sequence < 3U; sequence++) {
        bool triggered = false;
        for (unsigned wait = 0U; wait < 200U && !triggered; wait++) {
            triggered = building_clock_animals_trigger(&simulation, &world);
            if (!triggered)
                (void)building_clock_simulation_step(&simulation, &world, 50U);
        }
        assert(triggered);
        while (simulation.state.animals.phase != BUILDING_CLOCK_ANIMALS_DORMANT && simulation.state.animals.elapsed_ms < 240000U)
            (void)building_clock_simulation_step(&simulation, &world, 50U);
        assert(simulation.state.animals.sequences_completed == sequence + 1U);
    }
}

static void test_frequency(void) {
    setup(UINT64_C(0xf9fd2ded6d5b25c6));
    assert(simulation.state.animals.next_start_ms >= 180000U && simulation.state.animals.next_start_ms <= 300000U);
    for (uint32_t ms = 0U; ms < 2100000U; ms += 1000U)
        assert(building_clock_simulation_step(&simulation, &world, 1000U).status == BUILDING_CLOCK_SIMULATION_OK);
    printf("Automatic stories: %u started, %u completed\n", simulation.state.animals.sequences_started, simulation.state.animals.sequences_completed);
    fflush(stdout);
    assert(simulation.state.animals.sequences_completed >= 6U && simulation.state.animals.sequences_completed <= 11U);
    assert(simulation.state.animals.sequences_started - simulation.state.animals.sequences_completed <= 1U);
    puts("Automatic frequency: 6..11 complete stories in 35 simulated minutes, no overlapping stories");
}

static void benchmark(void) {
    const uint32_t quanta = 100000U;
    for (unsigned active = 0U; active < 2U; active++) {
        setup(UINT64_C(0x6a09e667f3bcc909));
        simulation.animals_enabled = false;
        clock_t total = 0, maximum = 0;
        for (uint32_t step = 0U; step < quanta; step++) {
            if (active != 0U && simulation.state.animals.phase == BUILDING_CLOCK_ANIMALS_DORMANT)
                assert(building_clock_animals_trigger(&simulation, &world));
            simulation.state.elapsed_ms += 50U;
            const clock_t begin = clock();
            building_clock_animals_step(&simulation, &world, 50U);
            const clock_t used = clock() - begin;
            total += used;
            maximum = used > maximum ? used : maximum;
        }
        printf("Animal CPU only (%s): %.3f us/50ms step, maximum %.3f us, stories=%u queries=%u; host default build, clock-call overhead included\n", active != 0U ? "continuous stories" : "dormant",
               (double)total * 1e6 / CLOCKS_PER_SEC / quanta, (double)maximum * 1e6 / CLOCKS_PER_SEC, simulation.state.animals.sequences_completed, simulation.state.animals.routes_planned);
    }
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IONBF, 0U);
    if (argc > 1 && strcmp(argv[1], "--benchmark") == 0) {
        benchmark();
        return 0;
    }
    const unsigned roots = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 0) : 32U;
    assert(roots > 0U && roots <= 256U);
    for (unsigned cat = 0U; cat < 2U; cat++)
        for (unsigned ladder = 0U; ladder < 2U; ladder++)
            for (unsigned overtaking = 0U; overtaking < 2U; overtaking++)
                test_passing_jump(cat != 0U, ladder != 0U, overtaking != 0U);
    test_eating_does_not_wait_for_cat();
    test_ladder_landing(false);
    test_ladder_landing(true);
    test_batch(roots);
    test_cancel_and_repeat();
    test_frequency();
    printf("Animal sizes: actor=%zu story=%zu state=%zu simulation=%zu snapshot=%zu\n", sizeof(building_clock_animal_t), sizeof(building_clock_animal_story_t),
           sizeof(building_clock_simulation_state_t), sizeof(building_clock_simulation_t), sizeof(building_clock_scene_snapshot_t));
    return 0;
}
