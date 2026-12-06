#include "building_clock_generator.h"
#include "building_clock_scene.h"
#include "building_clock_world_selection.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static unsigned int failures;

static void expect_true(bool condition, const char* description) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", description);
        failures++;
    }
}

static bool point_in_rect(building_clock_point_t point, building_clock_rect_t rect) {
    return point.x >= rect.x && point.y >= rect.y && point.x < (int32_t)rect.x + rect.width && point.y < (int32_t)rect.y + rect.height;
}

static void make_scene(building_clock_world_t* world, building_clock_simulation_t* simulation) {
    const building_clock_world_selection_result_t selection = building_clock_select_world(world, UINT64_C(0x243f6a8885a308d3), BUILDING_CLOCK_GENERATOR_VERSION);
    expect_true(selection.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || selection.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK, "scene test world is accepted");
    expect_true(building_clock_simulation_init(simulation, world, 6U) == BUILDING_CLOCK_SIMULATION_OK, "scene test simulation initializes");
    expect_true(building_clock_simulation_set_time(simulation, world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK, "scene test initial time is set");
}

static void test_capture_is_deterministic_and_read_only(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    make_scene(&world, &simulation);

    const building_clock_simulation_t before = simulation;
    building_clock_scene_snapshot_t first;
    building_clock_scene_snapshot_t second;
    expect_true(building_clock_scene_capture(&world, &simulation, &first) == BUILDING_CLOCK_SCENE_OK, "first scene capture succeeds");
    expect_true(building_clock_scene_capture(&world, &simulation, &second) == BUILDING_CLOCK_SCENE_OK, "second scene capture succeeds");
    expect_true(first.world == &world && second.world == &world, "scene references the immutable accepted world");
    expect_true(memcmp(&first.state, &second.state, sizeof(first.state)) == 0 && memcmp(&first.navigation, &second.navigation, sizeof(first.navigation)) == 0 &&
                    memcmp(&first.metrics, &second.metrics, sizeof(first.metrics)) == 0 &&
                    memcmp(first.worker_presentation_positions, second.worker_presentation_positions, sizeof(first.worker_presentation_positions)) == 0,
                "unchanged simulation produces byte-equivalent semantic snapshots");
    expect_true(memcmp(&before, &simulation, sizeof(simulation)) == 0, "scene capture does not mutate simulation state");
}

static void test_broad_area_worker_spacing(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    make_scene(&world, &simulation);

    const uint8_t shared_node = world.worker_spawns[0].nav_node_id;
    expect_true(building_clock_navigation_node_capacity(&world, shared_node) > 1U, "spacing fixture uses a broad semantic location");
    const building_clock_point_t shared_position = world.navigation.nodes[shared_node].position;
    for (uint8_t worker = 0U; worker < 4U; worker++) {
        simulation.state.workers[worker].state = BUILDING_CLOCK_WORKER_IDLE;
        simulation.state.workers[worker].position = shared_position;
        simulation.state.workers[worker].current_node_id = shared_node;
        simulation.state.workers[worker].reserved_edge_id = BUILDING_CLOCK_INVALID_EDGE_ID;
    }

    building_clock_scene_snapshot_t snapshot;
    expect_true(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK, "shared broad-area scene capture succeeds");
    for (uint8_t first = 0U; first < 4U; first++) {
        expect_true(snapshot.state.workers[first].position.x == shared_position.x && snapshot.state.workers[first].position.y == shared_position.y,
                    "presentation spacing does not alter logical worker occupancy");
        for (uint8_t second = (uint8_t)(first + 1U); second < 4U; second++) {
            expect_true(snapshot.worker_presentation_positions[first].x != snapshot.worker_presentation_positions[second].x ||
                            snapshot.worker_presentation_positions[first].y != snapshot.worker_presentation_positions[second].y,
                        "workers sharing a broad location remain individually visible");
        }
    }
}

static void test_mid_edge_worker_and_active_job(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    make_scene(&world, &simulation);

    building_clock_worker_t* worker = &simulation.state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_CLIMB;
    worker->facing = BUILDING_CLOCK_FACING_LEFT;
    worker->current_job_id = 4U;
    worker->reserved_edge_id = 3U;
    worker->reserved_destination_node_id = 7U;
    worker->edge_progress_per_mille = 375U;
    worker->position = (building_clock_point_t){.x = 123, .y = 234};
    simulation.state.jobs[4] = (building_clock_job_t){
        .kind = BUILDING_CLOCK_JOB_INSPECT,
        .status = BUILDING_CLOCK_JOB_ACTIVE,
        .target_node_id = 7U,
        .reserved_worker_id = 0U,
    };
    simulation.state.used_job_slot_count = 1U;

    building_clock_scene_snapshot_t snapshot;
    expect_true(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK, "mid-edge scene capture succeeds");
    expect_true(snapshot.state.workers[0].position.x == 123 && snapshot.state.workers[0].position.y == 234 && snapshot.state.workers[0].edge_progress_per_mille == 375U,
                "snapshot preserves interpolated worker position and edge progress");
    expect_true(snapshot.state.workers[0].state == BUILDING_CLOCK_WORKER_CLIMB && snapshot.state.workers[0].facing == BUILDING_CLOCK_FACING_LEFT, "snapshot preserves worker pose semantics");
    expect_true(snapshot.state.jobs[4].kind == BUILDING_CLOCK_JOB_INSPECT && snapshot.state.jobs[4].status == BUILDING_CLOCK_JOB_ACTIVE, "snapshot exposes the worker's active semantic job");
}

static void test_collapse_scene_contents(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    make_scene(&world, &simulation);
    expect_true(building_clock_simulation_set_time(&simulation, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK, "collapse scene transition starts");

    bool saw_hazard = false;
    bool saw_falling = false;
    bool saw_debris = false;
    for (uint32_t elapsed = 0U; elapsed < 8000U; elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        (void)building_clock_simulation_step(&simulation, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        building_clock_scene_snapshot_t snapshot;
        expect_true(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK, "transition scene capture succeeds");
        saw_hazard |= snapshot.state.hazard_count > 0U;
        saw_falling |= snapshot.state.falling_section_count > 0U;
        saw_debris |= snapshot.state.used_debris_slot_count > 0U;
        for (uint8_t hazard = 0U; hazard < snapshot.state.hazard_count; hazard++) {
            expect_true(snapshot.state.hazards[hazard].source_digit_id < BUILDING_CLOCK_DIGIT_COUNT, "snapshot hazard references a valid digit");
            for (uint8_t safe = 0U; safe < snapshot.state.hazards[hazard].safe_node_count; safe++) {
                expect_true(snapshot.state.hazards[hazard].safe_node_ids[safe] < world.navigation.node_count, "snapshot hazard references a valid retreat node");
            }
        }
        for (uint8_t falling = 0U; falling < snapshot.state.falling_section_count; falling++) {
            const building_clock_falling_section_t* section = &snapshot.state.falling_sections[falling];
            expect_true(section->source_digit_id < BUILDING_CLOCK_DIGIT_COUNT, "falling section references a valid digit");
            if (section->source_digit_id < BUILDING_CLOCK_DIGIT_COUNT && section->target_debris_bay_id < world.debris_bay_count) {
                expect_true(point_in_rect(section->landing_position, world.digit_work_areas[section->source_digit_id].collapse_catch_area), "snapshot exposes a valid local landing target");
                expect_true(section->progress_per_mille <= 1000U, "snapshot exposes bounded fall progress");
            }
        }
    }
    expect_true(saw_hazard && saw_falling && saw_debris, "snapshot exposes hazard, falling-section, and settled-debris phases");
}

static void test_invalid_counts_are_rejected(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    make_scene(&world, &simulation);
    building_clock_scene_snapshot_t snapshot;

    simulation.state.worker_count = BUILDING_CLOCK_MAX_WORKERS + 1U;
    expect_true(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_INVALID_STATE, "snapshot rejects an invalid runtime count");
    expect_true(snapshot.world == NULL, "failed capture clears the output snapshot");
}

static void test_temporary_erection_and_site_events(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    make_scene(&world, &simulation);
    const building_clock_temp_attachment_set_t* attachment = &world.temp_attachment_sets[0];
    uint8_t node = BUILDING_CLOCK_INVALID_ID;
    for (uint8_t id = 0U; id < world.navigation.node_count; id++) {
        const building_clock_nav_node_t* candidate = &world.navigation.nodes[id];
        if (candidate->source_kind == BUILDING_CLOCK_NAV_SOURCE_TEMP_ATTACHMENT && candidate->source_id == 0U && candidate->source_point_id + 1U == attachment->anchor_count)
            node = id;
    }
    expect_true(node != BUILDING_CLOCK_INVALID_ID, "erection fixture has a generated lower attachment node");
    if (node == BUILDING_CLOCK_INVALID_ID)
        return;
    expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "single rigger fixture initializes");
    building_clock_navigation_reset_reservations(&simulation.navigation);
    simulation.state.workers[0].current_node_id = node;
    simulation.state.workers[0].position = world.navigation.nodes[node].position;
    (void)building_clock_navigation_reserve_node(&world, &simulation.navigation, node, 0U);
    simulation.state.temp_structures[0] = (building_clock_temp_structure_t){.kind = attachment->kind, .status = BUILDING_CLOCK_TEMP_STRUCTURE_BUILDING, .attachment_set_id = 0U, .assigned_job_id = 0U};
    simulation.state.used_temp_structure_slot_count = 1U;
    simulation.state.jobs[0] = (building_clock_job_t){.kind = BUILDING_CLOCK_JOB_INSTALL_TEMP_LADDER,
                                                      .status = BUILDING_CLOCK_JOB_PENDING,
                                                      .subject = {.kind = BUILDING_CLOCK_JOB_SUBJECT_TEMP_STRUCTURE, .object_id = 0U},
                                                      .source_node_id = BUILDING_CLOCK_INVALID_ID,
                                                      .target_node_id = node,
                                                      .reserved_worker_id = BUILDING_CLOCK_INVALID_ID,
                                                      .action_duration_ms = 1200U};
    simulation.state.used_job_slot_count = 1U;
    simulation.state.jobs[0].status = BUILDING_CLOCK_JOB_ACTIVE;
    simulation.state.jobs[0].reserved_worker_id = 0U;
    simulation.state.workers[0].current_job_id = 0U;
    simulation.state.workers[0].state = BUILDING_CLOCK_WORKER_HAMMER;
    (void)building_clock_simulation_step(&simulation, &world, 400U);
    building_clock_scene_snapshot_t snapshot;
    expect_true(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK, "partially erected access captures");
    expect_true(snapshot.state.temp_structures[0].progress_per_mille > 0U && snapshot.state.temp_structures[0].progress_per_mille < 1000U, "access erection exposes actual partial progress");
    (void)building_clock_simulation_step(&simulation, &world, 1000U);
    expect_true(simulation.state.temp_structures[0].status == BUILDING_CLOCK_TEMP_STRUCTURE_ACTIVE && simulation.state.temp_structures[0].progress_per_mille == 1000U,
                "erection completes before the temporary connection becomes active");

    make_scene(&world, &simulation);
    (void)building_clock_simulation_set_time(&simulation, &world, 14U, 38U);
    bool landed = false, seated = false, cleared = false;
    for (unsigned elapsed = 0U; elapsed < 100000U; elapsed += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        expect_true(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK, "semantic event capture succeeds");
        for (unsigned id = 0U; id < BUILDING_CLOCK_RECENT_SITE_EVENTS; id++) {
            const building_clock_site_event_t* event = &snapshot.state.recent_site_events[id];
            landed |= event->kind == BUILDING_CLOCK_SITE_RUBBLE_LANDED;
            seated |= event->kind == BUILDING_CLOCK_SITE_BRICK_SEATED;
            cleared |= event->kind == BUILDING_CLOCK_SITE_RUBBLE_CLEARED;
            expect_true(event->kind == BUILDING_CLOCK_SITE_NO_EVENT || (event->elapsed_ms <= snapshot.state.elapsed_ms && event->digit_id < BUILDING_CLOCK_DIGIT_COUNT),
                        "event history has valid deterministic timestamps and subjects");
        }
    }
    expect_true(landed && seated && cleared, "shared simulation emits actual landing, clearing and brick-placement milestones");
}

static void test_recovery_and_passing_snapshot(void) {
    building_clock_world_t world;
    building_clock_simulation_t simulation;
    make_scene(&world, &simulation);
    simulation.state.workers[0].passing_side = 1;
    simulation.state.workers[0].carried_debris_id = 0U;
    simulation.state.debris[0] = (building_clock_debris_t){.status = BUILDING_CLOCK_DEBRIS_CARRIED, .reserved_worker_id = 0U};
    simulation.state.used_debris_slot_count = 1U;
    simulation.state.recovery_sacks[0] = 2U;
    simulation.state.carts[0].rubble_sacks = 3U;
    const building_clock_simulation_t original = simulation;
    building_clock_scene_snapshot_t snapshot;
    expect_true(building_clock_scene_capture(&world, &simulation, &snapshot) == BUILDING_CLOCK_SCENE_OK, "recovery scene capture succeeds");
    expect_true(snapshot.state.workers[0].carried_debris_id == 0U && snapshot.state.debris[0].status == BUILDING_CLOCK_DEBRIS_CARRIED && snapshot.state.recovery_sacks[0] == 2U &&
                    snapshot.state.carts[0].rubble_sacks == 3U,
                "snapshot preserves real carried, stored and trolley cargo");
    expect_true(snapshot.worker_presentation_positions[0].y == simulation.state.workers[0].position.y + 3, "passing depth is separate from graph-surface coordinates");
    expect_true(memcmp(&simulation, &original, sizeof(simulation)) == 0, "recovery and passing extraction never mutates simulation");
}

static void test_presentation_interpolation(void) {
    static building_clock_world_t world;
    static building_clock_simulation_t simulation;
    static building_clock_scene_snapshot_t from, to, result, original_from, original_to;
    make_scene(&world, &simulation);
    expect_true(building_clock_scene_capture(&world, &simulation, &from) == BUILDING_CLOCK_SCENE_OK, "interpolation fixture captures");
    from.state.elapsed_ms = 1000U;
    from.state.workers[0].position = (building_clock_point_t){100, 200};
    from.worker_presentation_positions[0] = from.state.workers[0].position;
    from.state.workers[0].state_elapsed_ms = 100U;
    from.state.loads[0] = (building_clock_load_t){.status = BUILDING_CLOCK_LOAD_CARRIED, .position = {107, 190}, .carrier_worker_id = 0};
    from.state.falling_section_count = 1U;
    from.state.falling_sections[0] = (building_clock_falling_section_t){.source_digit_id = 3, .source_section_id = 1, .elapsed_ms = 100};
    to = from;
    to.state.elapsed_ms = 1050U;
    to.state.workers[0].position = (building_clock_point_t){104, 196};
    to.worker_presentation_positions[0] = to.state.workers[0].position;
    to.state.workers[0].state_elapsed_ms = 150U;
    to.state.loads[0].position = (building_clock_point_t){111, 186};
    to.state.falling_sections[0].elapsed_ms = 150;
    original_from = from;
    original_to = to;
    building_clock_scene_interpolate(&from, &to, 1025U, &result);
    expect_true(result.state.elapsed_ms == 1025U && result.worker_presentation_positions[0].x == 102 && result.worker_presentation_positions[0].y == 198,
                "half-quantum worker position lies between authoritative samples");
    expect_true(result.state.workers[0].state_elapsed_ms == 125 && result.state.loads[0].position.x == 109 && result.state.loads[0].position.y == 188 &&
                    result.state.falling_sections[0].elapsed_ms == 125,
                "action, carried material and brick-fall clock advance together");
    expect_true(memcmp(&from, &original_from, sizeof(from)) == 0 && memcmp(&to, &original_to, sizeof(to)) == 0, "interpolation never mutates authoritative samples");
    building_clock_scene_interpolate(&from, &to, 999U, &result);
    expect_true(memcmp(&from, &result, sizeof(result)) == 0, "presentation clamps to the previous sample");
    building_clock_scene_interpolate(&from, &to, 1050U, &result);
    expect_true(memcmp(&to, &result, sizeof(result)) == 0, "sample boundary exactly preserves original artwork inputs");
    building_clock_scene_interpolate(&from, &to, 1100U, &result);
    expect_true(memcmp(&to, &result, sizeof(result)) == 0, "presentation never predicts beyond known state");
    to.state.loads[0].carrier_worker_id = 1;
    to.state.workers[0].incarnation++;
    to.state.workers[0].current_job_id = 4;
    to.state.falling_section_count = 0;
    building_clock_scene_interpolate(&from, &to, 1025U, &result);
    expect_true(result.state.loads[0].carrier_worker_id == 0 && result.state.loads[0].position.x == 107 && result.state.workers[0].position.x == 100 &&
                    result.state.workers[0].current_job_id == from.state.workers[0].current_job_id && result.state.falling_section_count == 1,
                "replacements, handoffs, cancelled jobs and rubble settlement change at the known boundary");
}

int main(void) {
    test_capture_is_deterministic_and_read_only();
    test_broad_area_worker_spacing();
    test_mid_edge_worker_and_active_job();
    test_collapse_scene_contents();
    test_invalid_counts_are_rejected();
    test_temporary_erection_and_site_events();
    test_recovery_and_passing_snapshot();
    test_presentation_interpolation();

    if (failures != 0U) {
        fprintf(stderr, "%u Building Clock scene test(s) failed\n", failures);
        return 1;
    }
    puts("Building Clock scene tests passed");
    return 0;
}
