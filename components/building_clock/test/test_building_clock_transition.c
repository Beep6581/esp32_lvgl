#include "building_clock_accidents.h"
#include "building_clock_generator.h"
#include "building_clock_geometry.h"
#include "building_clock_simulation.h"
#include "building_clock_world_selection.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TRANSITION_TIMEOUT_MS 45000U
/* Includes real rope repositioning and roof return trips for every strip. */
#define FULL_TRANSITION_TIMEOUT_MS 600000U
#define TRANSITION_BATCH_COUNT 60U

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

static bool points_equal(building_clock_point_t first, building_clock_point_t second) {
    return first.x == second.x && first.y == second.y;
}

static building_clock_point_t rect_center(building_clock_rect_t rect) {
    return (building_clock_point_t){
        .x = (int16_t)(rect.x + (int16_t)(rect.width / 2U)),
        .y = (int16_t)(rect.y + (int16_t)(rect.height / 2U)),
    };
}

static void select_test_world(building_clock_world_t* world, uint64_t root_seed) {
    const building_clock_world_selection_result_t result = building_clock_select_world(world, root_seed, BUILDING_CLOCK_GENERATOR_VERSION);
    expect_true(result.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || result.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK, "transition test world is accepted");
}

static uint8_t time_digits(uint8_t hour, uint8_t minute, uint8_t digits[BUILDING_CLOCK_DIGIT_COUNT]) {
    digits[0] = (uint8_t)(hour / 10U);
    digits[1] = (uint8_t)(hour % 10U);
    digits[2] = (uint8_t)(minute / 10U);
    digits[3] = (uint8_t)(minute % 10U);
    return BUILDING_CLOCK_DIGIT_COUNT;
}

static uint8_t changed_digit_mask(uint8_t from_hour, uint8_t from_minute, uint8_t to_hour, uint8_t to_minute) {
    uint8_t from[BUILDING_CLOCK_DIGIT_COUNT];
    uint8_t to[BUILDING_CLOCK_DIGIT_COUNT];
    (void)time_digits(from_hour, from_minute, from);
    (void)time_digits(to_hour, to_minute, to);
    uint8_t mask = 0U;
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        if (from[digit] != to[digit]) {
            mask |= (uint8_t)(1U << digit);
        }
    }
    return mask;
}

static bool reached_handoff(const building_clock_simulation_t* simulation, uint8_t changed_mask) {
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_digit_lifecycle_t expected = (changed_mask & (uint8_t)(1U << digit)) != 0U ? BUILDING_CLOCK_DIGIT_CLEARING : BUILDING_CLOCK_DIGIT_STABLE;
        if (simulation->state.digits[digit].lifecycle != expected) {
            return false;
        }
    }
    return true;
}

static bool run_to_handoff(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t changed_mask) {
    uint32_t budget_ms = TRANSITION_TIMEOUT_MS;
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        if ((changed_mask & (uint8_t)(1U << digit)) == 0U) {
            continue;
        }
        const building_clock_digit_state_t* state = &simulation->state.digits[digit];
        const uint32_t candidate = simulation->pacing.preparation_ms + state->transition_delay_ms + state->evacuation_lead_ms +
                                   (uint32_t)state->outgoing.section_count * (simulation->pacing.section_failure_interval_ms + simulation->pacing.falling_section_ms) + simulation->pacing.settling_ms +
                                   1000U;
        if (candidate > budget_ms) {
            budget_ms = candidate;
        }
    }
    for (uint32_t elapsed = 0U; elapsed < budget_ms; elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        const building_clock_simulation_step_result_t result = building_clock_simulation_step(simulation, world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        if (result.status != BUILDING_CLOCK_SIMULATION_OK || result.unconsumed_ms != 0U) {
            return false;
        }
        if (reached_handoff(simulation, changed_mask)) {
            return true;
        }
    }
    return false;
}

static bool run_to_stable(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t* elapsed_ms) {
    for (uint32_t elapsed = 0U; elapsed < FULL_TRANSITION_TIMEOUT_MS; elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        const building_clock_simulation_step_result_t result = building_clock_simulation_step(simulation, world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        if (result.status != BUILDING_CLOCK_SIMULATION_OK || result.unconsumed_ms != 0U) {
            return false;
        }
        if (!building_clock_simulation_transition_active(simulation)) {
            if (elapsed_ms != NULL) {
                *elapsed_ms = elapsed + BUILDING_CLOCK_SIMULATION_QUANTUM_MS;
            }
            return true;
        }
    }
    for (uint8_t id = 0U; id < simulation->state.worker_count; id++) {
        const building_clock_worker_t* worker = &simulation->state.workers[id];
        fprintf(stderr, "Timeout: worker %u state %u job %u node %u destination %u rope %u\n", id, worker->state, worker->current_job_id, worker->current_node_id, worker->destination_node_id,
                worker->rope.phase);
        if (worker->route_node_index < worker->route_edge_count) {
            const uint8_t edge = worker->route_edge_ids[worker->route_node_index];
            const uint8_t next = worker->route_node_ids[worker->route_node_index + 1U];
            fprintf(stderr, "  route-purpose=%u edge=%u owners=%u next=%u kind=%u owners=%u\n", worker->route_purpose, edge, simulation->navigation.edge_owner_masks[edge], next,
                    world->navigation.nodes[next].kind, simulation->navigation.node_owner_masks[next]);
        }
    }
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        fprintf(stderr, " digit %u phase=%u\n", digit, simulation->state.digits[digit].lifecycle);
    }
    for (uint8_t id = 0U; id < BUILDING_CLOCK_MAX_JOBS; id++) {
        const building_clock_job_t* j = &simulation->state.jobs[id];
        if (j->status != BUILDING_CLOCK_JOB_UNUSED)
            fprintf(stderr, "job %u kind %u status %u digit %u section %u src %u dst %u\n", id, j->kind, j->status, j->subject.digit_id, j->subject.section_id, j->source_node_id, j->target_node_id);
    }
    return false;
}

static void drain_worker_egress(building_clock_simulation_t* simulation, const building_clock_world_t* world) {
    /* Test transition cleanup in isolation; otherwise legitimate new recovery
     * jobs may start climbing while this helper is draining old traversals. */
    const uint64_t next_recovery = simulation->next_recovery_dispatch_ms;
    simulation->next_recovery_dispatch_ms = UINT64_MAX;
    for (uint32_t elapsed = 0U; elapsed < 3000U; elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        (void)building_clock_simulation_step(simulation, world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
    }
    simulation->next_recovery_dispatch_ms = next_recovery;
}

static bool edge_reservations_clear(const building_clock_world_t* world, const building_clock_simulation_t* simulation) {
    for (uint16_t edge = 0U; edge < world->navigation.edge_count; edge++) {
        if (building_clock_navigation_edge_owner_mask(world, &simulation->navigation, edge) != 0U) {
            return false;
        }
    }
    for (uint8_t staging = 0U; staging < BUILDING_CLOCK_MAX_STAGING_AREAS; staging++) {
        if (simulation->state.staging_inventory[staging].quantity[BUILDING_CLOCK_MATERIAL_STRUCTURAL_SECTION] != 0U) {
            return false;
        }
    }
    for (uint8_t worker = 0U; worker < simulation->state.worker_count; worker++) {
        if (simulation->state.workers[worker].carried_load_id != BUILDING_CLOCK_INVALID_ID) {
            return false;
        }
    }
    return true;
}

static bool dependency_order_is_valid(const building_clock_simulation_t* simulation) {
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_digit_structure_t* structure = &simulation->state.digits[digit].incoming;
        for (uint8_t section = 0U; section < structure->section_count; section++) {
            if (structure->sections[section].status == BUILDING_CLOCK_SECTION_ABSENT || structure->sections[section].status == BUILDING_CLOCK_SECTION_STAGED) {
                continue;
            }
            for (uint8_t dependency = 0U; dependency < structure->section_count; dependency++) {
                if ((structure->sections[section].dependency_mask & (uint16_t)(1U << dependency)) != 0U && structure->sections[dependency].status != BUILDING_CLOCK_SECTION_SECURED) {
                    return false;
                }
            }
        }
    }
    return true;
}

static bool transition_resources_clean(const building_clock_simulation_t* simulation) {
    if (simulation->state.used_job_slot_count != 0U || simulation->state.used_debris_slot_count != 0U || simulation->state.used_temp_structure_slot_count != 0U ||
        simulation->state.falling_section_count != 0U || simulation->state.hazard_count != 0U) {
        return false;
    }
    /* A corrected clock retains obsolete delivered kits at their actual cache.
     * Counted, unowned stock is not a leaked active transport/section reference. */
    for (uint8_t id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++) {
        const building_clock_load_t* load = &simulation->state.loads[id];
        if (load->status != BUILDING_CLOCK_LOAD_UNUSED && (load->status != BUILDING_CLOCK_LOAD_LANDED || load->digit_id != BUILDING_CLOCK_INVALID_ID ||
                                                           load->carrier_worker_id != BUILDING_CLOCK_INVALID_ID || load->machinery_kind != BUILDING_CLOCK_MACHINERY_NONE)) {
            return false;
        }
    }
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_digit_state_t* state = &simulation->state.digits[digit];
        for (uint8_t section = 0U; section < state->outgoing.section_count; section++) {
            if (state->outgoing.sections[section].assigned_job_id != BUILDING_CLOCK_INVALID_ID) {
                return false;
            }
        }
        for (uint8_t section = 0U; section < state->incoming.section_count; section++) {
            if (state->incoming.sections[section].assigned_job_id != BUILDING_CLOCK_INVALID_ID) {
                return false;
            }
        }
    }
    for (uint8_t staging = 0U; staging < BUILDING_CLOCK_MAX_STAGING_AREAS; staging++) {
        if (simulation->state.staging_inventory[staging].quantity[BUILDING_CLOCK_MATERIAL_STRUCTURAL_SECTION] != 0U) {
            return false;
        }
    }
    for (uint8_t worker = 0U; worker < simulation->state.worker_count; worker++) {
        if (simulation->state.workers[worker].carried_load_id != BUILDING_CLOCK_INVALID_ID) {
            return false;
        }
    }
    return true;
}

static bool job_references_clear(const building_clock_simulation_t* simulation, uint8_t job_id) {
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_digit_structure_t* structures[] = {
            &simulation->state.digits[digit].outgoing,
            &simulation->state.digits[digit].incoming,
        };
        for (uint8_t structure = 0U; structure < 2U; structure++) {
            for (uint8_t section = 0U; section < structures[structure]->section_count; section++) {
                if (structures[structure]->sections[section].assigned_job_id == job_id) {
                    return false;
                }
            }
        }
    }
    return true;
}

static bool debris_is_valid(const building_clock_simulation_t* simulation, const building_clock_world_t* world) {
    uint8_t used_count = 0U;
    for (uint8_t debris = 0U; debris < BUILDING_CLOCK_MAX_DEBRIS_PIECES; debris++) {
        const building_clock_debris_t* item = &simulation->state.debris[debris];
        if (item->status == BUILDING_CLOCK_DEBRIS_UNUSED) {
            continue;
        }
        used_count++;
        if (item->source_digit_id >= BUILDING_CLOCK_DIGIT_COUNT || item->debris_bay_id >= world->debris_bay_count ||
            item->source_section_id >= simulation->state.digits[item->source_digit_id].outgoing.section_count || world->digit_work_areas[item->source_digit_id].debris_bay_id != item->debris_bay_id ||
            !point_in_rect(item->position, world->digit_work_areas[item->source_digit_id].collapse_catch_area)) {
            return false;
        }
    }
    return used_count == simulation->state.used_debris_slot_count;
}

static void verify_transition_result(const building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t changed_mask) {
    expect_true(reached_handoff(simulation, changed_mask), "changed digits reach clearing handoff and unchanged digits remain stable");
    expect_true(simulation->state.hazard_count == 0U && simulation->state.falling_section_count == 0U, "handoff has no active hazards or falling sections");
    expect_true(simulation->state.used_debris_slot_count <= BUILDING_CLOCK_MAX_DEBRIS_PIECES, "debris stays within fixed capacity");
    expect_true(debris_is_valid(simulation, world), "debris stays in the local catch area with valid service-bay and section references");
    expect_true(simulation->metrics.evacuation_failures == 0U && simulation->metrics.transition_capacity_delays == 0U, "transition has no evacuation or capacity failures");
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        const building_clock_digit_state_t* state = &simulation->state.digits[digit];
        for (uint8_t section = 0U; section < state->outgoing.section_count; section++) {
            const building_clock_section_status_t expected = (changed_mask & (uint8_t)(1U << digit)) != 0U ? BUILDING_CLOCK_SECTION_DEBRIS : BUILDING_CLOCK_SECTION_SECURED;
            expect_true(state->outgoing.sections[section].status == expected, "outgoing section status matches changed-digit lifecycle");
        }
    }
}

static void prepare_transition(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t from_hour, uint8_t from_minute, uint8_t to_hour, uint8_t to_minute,
                               uint8_t worker_count) {
    expect_true(building_clock_simulation_init(simulation, world, worker_count) == BUILDING_CLOCK_SIMULATION_OK, "transition simulation initializes");
    /* Isolate construction ownership; continuous tests cover incidental deaths. */
    expect_true(building_clock_accidents_set_interval(simulation, 0U), "isolated transition disables automatic fatal inspections");
    expect_true(building_clock_simulation_set_time(simulation, world, from_hour, from_minute) == BUILDING_CLOCK_SIMULATION_OK, "initial clock time is established without a transition");
    expect_true(building_clock_simulation_set_time(simulation, world, to_hour, to_minute) == BUILDING_CLOCK_SIMULATION_OK, "target clock time starts a transition");
}

static void test_single_digit_and_determinism(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x6a09e667f3bcc909));
    building_clock_simulation_t first;
    building_clock_simulation_t second;
    expect_true(building_clock_simulation_init(&first, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK, "clock API validation fixture initializes");
    expect_true(building_clock_simulation_set_time(&first, &world, 24U, 0U) == BUILDING_CLOCK_SIMULATION_INVALID_TIME, "clock API rejects an invalid hour");
    expect_true(building_clock_simulation_init(&first, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK, "first replay initializes");
    expect_true(building_clock_simulation_init(&second, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK, "second replay initializes");
    expect_true(building_clock_simulation_set_time(&first, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK, "first replay establishes time");
    expect_true(building_clock_simulation_set_time(&second, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK, "second replay establishes time");
    const uint8_t changed_mask = changed_digit_mask(14U, 37U, 14U, 38U);

    first.state.workers[0].position = rect_center(world.digit_work_areas[3].hazard_area);
    second.state.workers[0].position = first.state.workers[0].position;
    uint32_t required_lead_ms = 0U;
    expect_true(building_clock_simulation_required_transition_lead(&first, &world, 14U, 38U, &required_lead_ms) == BUILDING_CLOCK_SIMULATION_OK, "evacuation lead can be queried before scheduling");
    expect_true(building_clock_simulation_set_time(&first, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK, "first replay schedules target");
    expect_true(building_clock_simulation_set_time(&second, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK, "second replay schedules target");
    expect_true(required_lead_ms == first.pacing.preparation_ms + first.state.digits[3].evacuation_lead_ms, "reported lead includes preparation and route-derived evacuation time");
    expect_true(first.state.digits[3].lifecycle == BUILDING_CLOCK_DIGIT_PREPARING && first.state.digits[0].lifecycle == BUILDING_CLOCK_DIGIT_STABLE,
                "single-digit change starts only the minute-units lifecycle");
    expect_true(building_clock_simulation_set_time(&first, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK, "repeating the current target is an idempotent update");

    for (uint32_t elapsed = 0U; elapsed < TRANSITION_TIMEOUT_MS && !reached_handoff(&first, changed_mask); elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        (void)building_clock_simulation_step(&first, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        (void)building_clock_simulation_step(&second, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        expect_true(memcmp(&first, &second, sizeof(first)) == 0, "identical transition replay remains byte-equivalent");
    }
    verify_transition_result(&first, &world, changed_mask);
    expect_true(first.state.digits[3].outgoing.numeral == 7U && first.state.digits[3].incoming.numeral == 8U, "changed digit retains outgoing seven and target eight plans");
    expect_true(first.metrics.workers_evacuated > 0U, "worker inside single-digit hazard is evacuated");
}

static void test_multi_digit_and_midnight(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0xbb67ae8584caa73b));

    building_clock_simulation_t rollover;
    prepare_transition(&rollover, &world, 14U, 59U, 15U, 0U, 6U);
    const uint8_t rollover_mask = changed_digit_mask(14U, 59U, 15U, 0U);
    expect_true(rollover.state.digits[1].transition_delay_ms < rollover.state.digits[2].transition_delay_ms &&
                    rollover.state.digits[2].transition_delay_ms < rollover.state.digits[3].transition_delay_ms,
                "multi-digit collapse uses deterministic changed-digit staggering");
    expect_true(run_to_handoff(&rollover, &world, rollover_mask), "14:59 to 15:00 reaches post-collapse handoff");
    verify_transition_result(&rollover, &world, rollover_mask);

    building_clock_simulation_t midnight;
    prepare_transition(&midnight, &world, 23U, 59U, 0U, 0U, BUILDING_CLOCK_MAX_WORKERS);
    const uint8_t midnight_mask = changed_digit_mask(23U, 59U, 0U, 0U);
    expect_true(midnight_mask == 0x0fU, "midnight changes all four digits");
    expect_true(run_to_handoff(&midnight, &world, midnight_mask), "23:59 to 00:00 reaches post-collapse handoff");
    verify_transition_result(&midnight, &world, midnight_mask);
    expect_true(midnight.metrics.peak_falling_sections <= BUILDING_CLOCK_MAX_FALLING_SECTIONS && midnight.metrics.peak_debris_pieces <= BUILDING_CLOCK_MAX_DEBRIS_PIECES,
                "midnight transition respects falling-section and debris capacities");
}

static void test_falling_sections_land_coherently(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x243f6a8885a308d3));
    building_clock_simulation_t simulation;
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 4U);

    building_clock_point_t expected_landings[BUILDING_CLOCK_MAX_DIGIT_SECTIONS] = {0};
    bool landing_seen[BUILDING_CLOCK_MAX_DIGIT_SECTIONS] = {false};
    const uint8_t digit_id = 3U;
    const building_clock_rect_t catch_area = world.digit_work_areas[digit_id].collapse_catch_area;
    const uint8_t section_count = simulation.state.digits[digit_id].outgoing.section_count;

    for (uint32_t elapsed = 0U; elapsed < TRANSITION_TIMEOUT_MS && !reached_handoff(&simulation, (uint8_t)(1U << digit_id)); elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        (void)building_clock_simulation_step(&simulation, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        for (uint8_t falling_id = 0U; falling_id < simulation.state.falling_section_count; falling_id++) {
            const building_clock_falling_section_t* falling = &simulation.state.falling_sections[falling_id];
            if (falling->source_digit_id != digit_id || falling->source_section_id >= section_count) {
                continue;
            }
            expect_true(point_in_rect(falling->landing_position, catch_area), "falling section landing target remains inside its local catch area");
            int32_t horizontal_drift = (int32_t)falling->landing_position.x - falling->start_position.x;
            horizontal_drift = horizontal_drift < 0 ? -horizontal_drift : horizontal_drift;
            expect_true(horizontal_drift <= 6, "falling masonry has only modest horizontal drift");
            expect_true(falling->progress_per_mille <= 1000U, "falling section exposes bounded deterministic progress");
            expect_true(falling->position.y >= falling->start_position.y && falling->position.y <= falling->landing_position.y,
                        "falling section follows a continuous vertical path to its landing target");
            if (!landing_seen[falling->source_section_id]) {
                expected_landings[falling->source_section_id] = falling->landing_position;
                landing_seen[falling->source_section_id] = true;
            } else {
                expect_true(points_equal(expected_landings[falling->source_section_id], falling->landing_position), "landing target remains fixed throughout a fall");
            }
        }
    }

    for (uint8_t section = 0U; section < section_count; section++) {
        expect_true(landing_seen[section], "every outgoing section exposes a landing target while falling");
    }
    for (uint8_t debris_id = 0U; debris_id < BUILDING_CLOCK_MAX_DEBRIS_PIECES; debris_id++) {
        const building_clock_debris_t* debris = &simulation.state.debris[debris_id];
        if (debris->status == BUILDING_CLOCK_DEBRIS_UNUSED || debris->source_digit_id != digit_id) {
            continue;
        }
        expect_true(debris->source_section_id < section_count && landing_seen[debris->source_section_id] && points_equal(debris->position, expected_landings[debris->source_section_id]),
                    "settled debris remains at its section's preselected landing target");
    }
}

static void test_individual_brick_collapse(void) {
    const building_clock_rect_t envelope = {40, 170, BUILDING_CLOCK_DIGIT_ENVELOPE_WIDTH, BUILDING_CLOCK_DIGIT_ENVELOPE_HEIGHT};
    const building_clock_rect_t catch_area = {44, 322, 70, 14};
    for (uint8_t numeral = 0U; numeral < 10U; numeral++) {
        for (building_clock_section_kind_t kind = BUILDING_CLOCK_SECTION_FOUNDATION; kind <= BUILDING_CLOCK_SECTION_LOWER_RIGHT_PIER; kind++) {
            building_clock_rect_t original[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
            const uint8_t total = building_clock_section_visible_bricks(envelope, numeral, kind, original);
            if (total == 0U) {
                continue;
            }
            for (uint16_t installed = 400U; installed <= 1000U; installed += 600U) {
                building_clock_falling_section_t section = {
                    .section_kind = kind,
                    .start_position = building_clock_rect_center(building_clock_section_bounds(envelope, kind)),
                    .source_numeral = numeral,
                    .failure_brick_id = (uint8_t)(total / 2U),
                    .masonry_progress_per_mille = installed,
                    .duration_ms = 900U,
                };
                section.landing_position = (building_clock_point_t){.x = (int16_t)(section.start_position.x + 2), .y = 332};
                const building_clock_falling_section_t saved = section;
                building_clock_falling_brick_t first[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                const uint8_t count = building_clock_falling_bricks(envelope, catch_area, &section, first);
                expect_true(count == ((uint32_t)total * installed + 999U) / 1000U, "only installed bricks participate in interrupted-digit collapse");
                uint8_t detached = 0U;
                for (uint8_t brick = 0U; brick < count; brick++) {
                    detached += first[brick].detached ? 1U : 0U;
                    expect_true(memcmp(&first[brick].bounds, &original[brick], sizeof(original[brick])) == 0, "all bricks start in their original masonry joints");
                }
                expect_true(detached == 1U, "each section starts failing at exactly one brick");
                expect_true(memcmp(&section, &saved, sizeof(section)) == 0, "trajectory sampling cannot mutate simulation state");
                int16_t previous_y[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                for (uint8_t brick = 0U; brick < count; brick++) {
                    previous_y[brick] = original[brick].y;
                }
                bool saw_tilt = false;
                for (uint32_t ms = 0U; ms <= section.duration_ms; ms += 25U) {
                    section.elapsed_ms = ms;
                    building_clock_falling_brick_t frame[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                    expect_true(building_clock_falling_bricks(envelope, catch_area, &section, frame) == count, "sampling preserves the installed masonry prefix throughout collapse");
                    for (uint8_t brick = 0U; brick < count; brick++) {
                        expect_true(frame[brick].bounds.y >= previous_y[brick], "successive visual samples never lift a falling brick");
                        expect_true(frame[brick].angle_degrees >= -30 && frame[brick].angle_degrees <= 30, "individual tilt stays subtle and bounded");
                        expect_true((frame[brick].detached && !frame[brick].settled) || frame[brick].angle_degrees == 0, "seated and settled bricks do not rotate");
                        saw_tilt |= frame[brick].angle_degrees != 0;
                        previous_y[brick] = frame[brick].bounds.y;
                    }
                }
                expect_true(saw_tilt, "falling bricks visibly tilt without independent angular state");
                section.elapsed_ms = 150U;
                building_clock_falling_brick_t moving[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                (void)building_clock_falling_bricks(envelope, catch_area, &section, moving);
                const uint8_t origin = (uint8_t)(section.failure_brick_id % count);
                uint32_t maximum_distance = 0U;
                for (uint8_t brick = 0U; brick < count; brick++) {
                    int32_t dx = (int32_t)original[brick].x - original[origin].x;
                    int32_t dy = (int32_t)original[brick].y - original[origin].y;
                    const uint32_t distance = (uint32_t)(dx < 0 ? -dx : dx) + (uint32_t)(dy < 0 ? -dy : dy);
                    if (distance > maximum_distance) {
                        maximum_distance = distance;
                    }
                }
                expect_true(moving[origin].bounds.y > original[origin].y, "the initiating brick falls before failure finishes spreading");
                for (uint8_t brick = 0U; brick < count; brick++) {
                    expect_true(moving[brick].bounds.y >= original[brick].y, "individual bricks fall downward, never rotate around a section center");
                    if (!moving[brick].detached) {
                        expect_true(memcmp(&moving[brick].bounds, &original[brick], sizeof(original[brick])) == 0, "unreached bricks remain seated while the wave spreads");
                    }
                    for (uint8_t other = 0U; other < count; other++) {
                        int32_t dx = (int32_t)original[brick].x - original[other].x;
                        int32_t dy = (int32_t)original[brick].y - original[other].y;
                        dx = dx < 0 ? -dx : dx;
                        dy = dy < 0 ? -dy : dy;
                        if (dx <= 11 && dy <= 12) {
                            int32_t delay = (int32_t)moving[brick].release_per_mille - (int32_t)moving[other].release_per_mille;
                            delay = delay < 0 ? -delay : delay;
                            const int32_t maximum_delay = maximum_distance > 0U ? (dx + dy) * 333 / (int32_t)maximum_distance + 1 : 0;
                            expect_true(delay <= maximum_delay, "failure spreads spatially to adjacent bricks, not by construction-array order");
                        }
                    }
                }
                section.elapsed_ms = section.duration_ms;
                building_clock_falling_brick_t landed[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                building_clock_falling_brick_t replay[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                (void)building_clock_falling_bricks(envelope, catch_area, &section, landed);
                (void)building_clock_falling_bricks(envelope, catch_area, &section, replay);
                const building_clock_debris_t debris = {
                    .section_kind = (uint8_t)kind,
                    .source_numeral = numeral,
                    .masonry_progress_per_mille = installed,
                    .position = section.landing_position,
                };
                building_clock_rect_t pile[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                expect_true(building_clock_debris_bricks(envelope, catch_area, &debris, pile) == count, "landed rubble preserves every installed brick");
                for (uint8_t brick = 0U; brick < count; brick++) {
                    expect_true(landed[brick].settled && landed[brick].progress_per_mille == 1000U, "all bricks settle inside the existing section fall window");
                    expect_true(landed[brick].bounds.x >= catch_area.x && landed[brick].bounds.y >= catch_area.y &&
                                    landed[brick].bounds.x + landed[brick].bounds.width <= catch_area.x + catch_area.width &&
                                    landed[brick].bounds.y + landed[brick].bounds.height <= catch_area.y + catch_area.height,
                                "whole landed bricks remain inside their own digit's catch geometry");
                    expect_true(points_equal(building_clock_rect_center(landed[brick].bounds), landed[brick].landing_position), "each brick reaches its own fixed landing position");
                    expect_true(memcmp(&landed[brick].bounds, &pile[brick], sizeof(pile[brick])) == 0, "settlement does not relocate or replace landed bricks");
                    expect_true(memcmp(&landed[brick].bounds, &replay[brick].bounds, sizeof(landed[brick].bounds)) == 0 && landed[brick].release_per_mille == replay[brick].release_per_mille,
                                "brick paths are deterministic without consuming random values during sampling");
                }
            }
        }
    }
}

static void test_falling_visuals_survive_new_target(void) {
    static const uint64_t seeds[] = {UINT64_C(0x6a09e667f3bcc909), UINT64_C(0x02ce5c58e42372d7), UINT64_C(0x7bac433ee14d632b), UINT64_C(0xaf4a0846691a0e44), UINT64_C(0xf9fd2ded6d5b25c6)};
    static const uint8_t times[][4] = {{14, 37, 14, 38}, {14, 59, 15, 0}, {23, 59, 0, 0}};
    for (unsigned root = 0U; root < sizeof(seeds) / sizeof(seeds[0]); root++) {
        building_clock_world_t world;
        select_test_world(&world, seeds[root]);
        for (unsigned scenario = 0U; scenario < sizeof(times) / sizeof(times[0]); scenario++) {
            building_clock_simulation_t simulation;
            prepare_transition(&simulation, &world, times[scenario][0], times[scenario][1], times[scenario][2], times[scenario][3], 6U);
            for (uint32_t ms = 0U; ms < TRANSITION_TIMEOUT_MS && simulation.state.falling_section_count == 0U; ms += 50U) {
                (void)building_clock_simulation_step(&simulation, &world, 50U);
            }
            expect_true(simulation.state.falling_section_count > 0U, "generated-world interruption catches an actual collapse");
            if (simulation.state.falling_section_count == 0U) {
                continue;
            }
            (void)building_clock_simulation_step(&simulation, &world, 150U);
            const building_clock_simulation_t before = simulation;
            const uint16_t minute = (uint16_t)(((uint16_t)times[scenario][2] * 60U + times[scenario][3] + 1U) % 1440U);
            expect_true(building_clock_simulation_set_time(&simulation, &world, (uint8_t)(minute / 60U), (uint8_t)(minute % 60U)) == BUILDING_CLOCK_SIMULATION_OK,
                        "the next minute is accepted during individual-brick collapse");
            expect_true(simulation.state.falling_section_count == before.state.falling_section_count &&
                            memcmp(simulation.state.falling_sections, before.state.falling_sections, sizeof(simulation.state.falling_sections)) == 0,
                        "new targets retain the physical outgoing sections, failure seeds and collapse clocks");
            for (uint8_t id = 0U; id < before.state.falling_section_count; id++) {
                const building_clock_falling_section_t* section = &simulation.state.falling_sections[id];
                const building_clock_digit_work_area_t* area = &world.digit_work_areas[section->source_digit_id];
                building_clock_falling_brick_t old_frame[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                building_clock_falling_brick_t new_frame[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
                const uint8_t count = building_clock_falling_bricks(area->envelope, area->collapse_catch_area, &before.state.falling_sections[id], old_frame);
                expect_true(building_clock_falling_bricks(area->envelope, area->collapse_catch_area, section, new_frame) == count, "rollover does not invent or discard falling visual bricks");
                for (uint8_t brick = 0U; brick < count; brick++) {
                    expect_true(memcmp(&old_frame[brick].bounds, &new_frame[brick].bounds, sizeof(old_frame[brick].bounds)) == 0 && old_frame[brick].angle_degrees == new_frame[brick].angle_degrees,
                                "new target digits cannot change old bricks' sampled positions or tilt");
                }
            }
            building_clock_simulation_t replay = simulation;
            for (uint32_t ms = 0U; ms < FULL_TRANSITION_TIMEOUT_MS && building_clock_simulation_transition_active(&simulation); ms += 50U) {
                (void)building_clock_simulation_step(&simulation, &world, 50U);
                (void)building_clock_simulation_step(&replay, &world, 50U);
            }
            expect_true(!building_clock_simulation_transition_active(&simulation) && transition_resources_clean(&simulation),
                        "interrupted collapse and latest-target rebuilding clean up all resources");
            expect_true(memcmp(&simulation, &replay, sizeof(simulation)) == 0 && simulation.metrics.evacuation_failures == 0U, "interrupted-collapse replay and worker safety remain deterministic");
        }
    }
}

static void test_brick_sampler_duration_bounds(void) {
    const building_clock_rect_t envelope = {40, 170, 78, 144};
    const building_clock_rect_t catch_area = {44, 322, 70, 14};
    building_clock_falling_section_t section = {
        .section_kind = BUILDING_CLOCK_SECTION_TOP_BEAM,
        .source_numeral = 8U,
        .masonry_progress_per_mille = 1000U,
        .duration_ms = UINT32_MAX,
        .elapsed_ms = UINT32_MAX / 2U,
        .start_position = building_clock_rect_center(building_clock_section_bounds(envelope, BUILDING_CLOCK_SECTION_TOP_BEAM)),
        .landing_position = {80, 332},
    };
    building_clock_falling_brick_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
    const uint8_t count = building_clock_falling_bricks(envelope, catch_area, &section, bricks);
    expect_true(count > 0U, "normalized collapse sampling supports the full uint32 duration range");
    section.elapsed_ms = UINT32_MAX;
    expect_true(building_clock_falling_bricks(envelope, catch_area, &section, bricks) == count, "maximum-duration endpoint preserves the brick prefix");
    for (uint8_t brick = 0U; brick < count; brick++) {
        expect_true(bricks[brick].settled && bricks[brick].angle_degrees == 0, "maximum-duration collapse terminates in the same flat pile");
    }
    section.duration_ms = 0U;
    expect_true(building_clock_falling_bricks(envelope, catch_area, &section, bricks) == 0U, "zero-duration sampling cannot divide by zero");
    section.duration_ms = 1U;
    expect_true(building_clock_falling_bricks(envelope, catch_area, &section, bricks) == count, "minimum nonzero duration also terminates safely");
    section.masonry_progress_per_mille = 1001U;
    expect_true(building_clock_falling_bricks(envelope, catch_area, &section, bricks) == 0U, "invalid masonry prefixes cannot overrun transient output");
}

static uint16_t required_capability(building_clock_job_kind_t kind) {
    return kind == BUILDING_CLOCK_JOB_INSPECT ? BUILDING_CLOCK_WORKER_CAN_INSPECT : BUILDING_CLOCK_WORKER_CAN_BUILD;
}

static void make_active_job(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id, building_clock_job_kind_t kind, uint8_t* job_id) {
    const building_clock_simple_job_spec_t spec = {
        .kind = kind,
        .priority = 20U,
        .target_node_id = simulation->state.workers[worker_id].current_node_id,
        .required_worker_capabilities = required_capability(kind),
        .action_duration_ms = 5000U,
    };
    expect_true(building_clock_simulation_add_job(simulation, world, &spec, job_id) == BUILDING_CLOCK_SIMULATION_OK, "interruption job is added");
    simulation->state.jobs[*job_id].status = BUILDING_CLOCK_JOB_ACTIVE;
    simulation->state.jobs[*job_id].reserved_worker_id = worker_id;
    simulation->state.workers[worker_id].current_job_id = *job_id;
    simulation->state.workers[worker_id].route_purpose = BUILDING_CLOCK_WORKER_ROUTE_JOB;
}

static void test_worker_interruption(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x3c6ef372fe94f82b));
    building_clock_simulation_t simulation;
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 4U);
    for (uint32_t elapsed = 0U; elapsed < 450U; elapsed += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
    }

    /* Supply now starts during preparation. Remove those real jobs before
     * installing the three deliberately controlled interruption states. */
    for (uint8_t id = 0U; id < BUILDING_CLOCK_MAX_JOBS; id++) {
        const building_clock_job_status_t status = simulation.state.jobs[id].status;
        if (status == BUILDING_CLOCK_JOB_PENDING || status == BUILDING_CLOCK_JOB_ACTIVE || status == BUILDING_CLOCK_JOB_RESERVED || status == BUILDING_CLOCK_JOB_BLOCKED) {
            (void)building_clock_simulation_cancel_job(&simulation, &world, id);
        }
    }
    const uint32_t interrupted_before = simulation.metrics.jobs_interrupted;

    uint8_t jobs[3];
    make_active_job(&simulation, &world, 1U, BUILDING_CLOCK_JOB_PATROL, &jobs[0]);
    make_active_job(&simulation, &world, 2U, BUILDING_CLOCK_JOB_INSPECT, &jobs[1]);
    make_active_job(&simulation, &world, 3U, BUILDING_CLOCK_JOB_SECURE_SECTION, &jobs[2]);
    simulation.state.workers[1].state = BUILDING_CLOCK_WORKER_WALK;
    simulation.state.workers[2].state = BUILDING_CLOCK_WORKER_INSPECT;
    simulation.state.workers[3].state = BUILDING_CLOCK_WORKER_WAIT;
    simulation.state.digits[3].outgoing.sections[0].assigned_job_id = jobs[1];

    const uint16_t edge_id = 0U;
    const uint8_t destination = world.navigation.edges[edge_id].to_node_id;
    expect_true(building_clock_navigation_reserve_edge(&world, &simulation.navigation, edge_id, 1U) == BUILDING_CLOCK_RESERVATION_ACQUIRED, "walking worker holds an edge before interruption");
    expect_true(building_clock_navigation_reserve_node(&world, &simulation.navigation, destination, 1U) == BUILDING_CLOCK_RESERVATION_ACQUIRED,
                "walking worker holds a destination before interruption");
    simulation.state.workers[1].reserved_edge_id = edge_id;
    simulation.state.workers[1].reserved_destination_node_id = destination;
    simulation.state.workers[1].route_node_count = 2U;
    simulation.state.workers[1].route_edge_count = 1U;
    simulation.state.workers[1].route_node_ids[0] = simulation.state.workers[1].current_node_id;
    simulation.state.workers[1].route_node_ids[1] = destination;
    simulation.state.workers[1].route_edge_ids[0] = (uint8_t)edge_id;

    const building_clock_point_t danger = rect_center(world.digit_work_areas[3].hazard_area);
    for (uint8_t worker = 0U; worker < simulation.state.worker_count; worker++) {
        simulation.state.workers[worker].position = danger;
    }

    (void)building_clock_simulation_step(&simulation, &world, 50U);
    expect_true(simulation.state.digits[3].lifecycle == BUILDING_CLOCK_DIGIT_EVACUATING, "hazard activates after preparation");
    expect_true(simulation.metrics.jobs_interrupted - interrupted_before == 3U, "walking, action, and waiting jobs are interrupted by safety");
    for (uint8_t worker = 0U; worker < simulation.state.worker_count; worker++) {
        expect_true(simulation.state.workers[worker].route_purpose == BUILDING_CLOCK_WORKER_ROUTE_EVACUATION && simulation.state.workers[worker].evacuation_digit_id == 3U,
                    "idle and working occupants begin generated safe-retreat routes");
    }
    for (uint8_t job = 0U; job < 3U; job++) {
        expect_true(simulation.state.jobs[jobs[job]].status == BUILDING_CLOCK_JOB_CANCELLED, "interrupted ordinary job is cancelled");
        expect_true(job_references_clear(&simulation, jobs[job]), "interrupted job has no stale section owner reference");
    }
    expect_true(building_clock_navigation_edge_owner_mask(&world, &simulation.navigation, edge_id) == 0U, "evacuation interruption releases active traversal reservation");

    const uint8_t changed_mask = changed_digit_mask(14U, 37U, 14U, 38U);
    expect_true(run_to_handoff(&simulation, &world, changed_mask), "interrupted-worker transition reaches handoff");
}

typedef struct {
    uint32_t transitions;
    uint32_t digits_changed;
    uint32_t workers_evacuated;
    uint32_t jobs_interrupted;
    uint32_t debris_created;
    uint32_t evacuation_failures;
    uint32_t capacity_delays;
    uint8_t maximum_falling;
    uint8_t maximum_debris;
} transition_batch_stats_t;

static transition_batch_stats_t run_transition_batch(void) {
    transition_batch_stats_t stats = {0};
    for (uint32_t index = 0U; index < TRANSITION_BATCH_COUNT; index++) {
        building_clock_world_t world;
        select_test_world(&world, UINT64_C(0x510e527fade682d1) + UINT64_C(0x9e3779b97f4a7c15) * (index % 4U));
        const uint16_t from_total = (uint16_t)((14U * 60U + index) % (24U * 60U));
        const uint16_t to_total = (uint16_t)((from_total + 1U) % (24U * 60U));
        const uint8_t from_hour = (uint8_t)(from_total / 60U);
        const uint8_t from_minute = (uint8_t)(from_total % 60U);
        const uint8_t to_hour = (uint8_t)(to_total / 60U);
        const uint8_t to_minute = (uint8_t)(to_total % 60U);
        const uint8_t changed_mask = changed_digit_mask(from_hour, from_minute, to_hour, to_minute);

        building_clock_simulation_t simulation;
        prepare_transition(&simulation, &world, from_hour, from_minute, to_hour, to_minute, 6U);
        expect_true(run_to_handoff(&simulation, &world, changed_mask), "long-run minute transition reaches handoff");
        verify_transition_result(&simulation, &world, changed_mask);

        stats.transitions++;
        stats.digits_changed += simulation.metrics.digits_changed;
        stats.workers_evacuated += simulation.metrics.workers_evacuated;
        stats.jobs_interrupted += simulation.metrics.jobs_interrupted;
        stats.debris_created += simulation.metrics.debris_created;
        stats.evacuation_failures += simulation.metrics.evacuation_failures;
        stats.capacity_delays += simulation.metrics.transition_capacity_delays;
        if (simulation.metrics.peak_falling_sections > stats.maximum_falling) {
            stats.maximum_falling = simulation.metrics.peak_falling_sections;
        }
        if (simulation.metrics.peak_debris_pieces > stats.maximum_debris) {
            stats.maximum_debris = simulation.metrics.peak_debris_pieces;
        }
    }
    return stats;
}

static void test_long_run_transition_batch(void) {
    const transition_batch_stats_t first = run_transition_batch();
    const transition_batch_stats_t replay = run_transition_batch();
    /* Struct returns need not preserve padding bytes. Compare every statistic,
     * not the two unspecified trailing bytes in this host-only summary. */
    expect_true(first.transitions == replay.transitions && first.digits_changed == replay.digits_changed && first.workers_evacuated == replay.workers_evacuated &&
                    first.jobs_interrupted == replay.jobs_interrupted && first.debris_created == replay.debris_created && first.evacuation_failures == replay.evacuation_failures &&
                    first.capacity_delays == replay.capacity_delays && first.maximum_falling == replay.maximum_falling && first.maximum_debris == replay.maximum_debris,
                "long-run transition batch replays deterministically");
    expect_true(first.transitions == TRANSITION_BATCH_COUNT && first.evacuation_failures == 0U && first.capacity_delays == 0U,
                "long-run transition batch completes without safety or capacity failures");

    printf("Transition batch: %" PRIu32 " minute changes, %" PRIu32 " digit collapses, %" PRIu32 " workers evacuated, %" PRIu32 " jobs interrupted\n", first.transitions, first.digits_changed,
           first.workers_evacuated, first.jobs_interrupted);
    printf("  debris: %" PRIu32 " created, max %u simultaneous; falling sections: max %u; evacuation failures: %" PRIu32 "; capacity delays: %" PRIu32 "\n", first.debris_created, first.maximum_debris,
           first.maximum_falling, first.evacuation_failures, first.capacity_delays);
}

static void test_complete_reconstruction_cycle(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x6a09e667f3bcc909));
    building_clock_simulation_t simulation;
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 6U);
    uint32_t elapsed_ms = 0U;
    const bool completed = run_to_stable(&simulation, &world, &elapsed_ms);
    expect_true(completed, "single digit completes collapse and reconstruction");
    if (!completed) {
        fprintf(stderr, "reconstruction stalled at %u ms in phase %u with %u jobs, %u loads, %u debris\n", FULL_TRANSITION_TIMEOUT_MS, simulation.state.digits[3].lifecycle,
                simulation.state.used_job_slot_count, simulation.state.used_load_slot_count, simulation.state.used_debris_slot_count);
        return;
    }
    expect_true(simulation.state.current_hour == 14U && simulation.state.current_minute == 38U && simulation.state.digits[3].current_digit == 8U, "completed reconstruction promotes the target time");
    expect_true(simulation.state.used_debris_slot_count == 0U && simulation.state.used_load_slot_count == 0U, "completed reconstruction clears debris and section loads");
    expect_true(simulation.metrics.sections_placed > 0U && simulation.metrics.sections_placed == simulation.metrics.sections_secured, "reconstruction places and secures semantic sections");
    expect_true(transition_resources_clean(&simulation), "completed reconstruction releases transition jobs, loads, debris, and temporary access");
    drain_worker_egress(&simulation, &world);
    expect_true(edge_reservations_clear(&world, &simulation), "completed reconstruction leaves no edge reservation leaks");

    expect_true(building_clock_simulation_set_time(&simulation, &world, 14U, 39U) == BUILDING_CLOCK_SIMULATION_OK, "completed simulation accepts the next minute target");
    expect_true(run_to_stable(&simulation, &world, NULL), "a subsequent digit transition also completes");
    expect_true(simulation.state.current_minute == 39U && transition_resources_clean(&simulation), "subsequent transition promotes and cleans ownership state");
    printf("Complete transition: %" PRIu32 " ms, %" PRIu32 " cleared, %" PRIu32 " sections, peak jobs %u, peak loads %u\n", elapsed_ms, simulation.metrics.debris_cleared,
           simulation.metrics.sections_secured, simulation.metrics.peak_job_slots, simulation.metrics.peak_load_slots);
}

static void test_full_replay_and_dependency_order(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x243f6a8885a308d3));
    building_clock_simulation_t first;
    building_clock_simulation_t replay;
    prepare_transition(&first, &world, 14U, 37U, 14U, 38U, 6U);
    prepare_transition(&replay, &world, 14U, 37U, 14U, 38U, 6U);
    bool completed = false;
    bool phases_seen[BUILDING_CLOCK_DIGIT_COMPLETE + 1U] = {false};
    bool saw_staged_load = false;
    bool saw_carried_load = false;
    bool saw_temporary_access = false;
    bool saw_clear_action = false;
    bool saw_hammer_action = false;
    bool saw_inspection = false;
    for (uint32_t elapsed = 0U; elapsed < FULL_TRANSITION_TIMEOUT_MS; elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        (void)building_clock_simulation_step(&first, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        (void)building_clock_simulation_step(&replay, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        phases_seen[first.state.digits[3].lifecycle] = true;
        saw_temporary_access |= first.state.used_temp_structure_slot_count > 0U;
        for (uint8_t load = 0U; load < BUILDING_CLOCK_MAX_LOADS; load++) {
            saw_staged_load |= first.state.loads[load].status == BUILDING_CLOCK_LOAD_STAGED;
            saw_carried_load |= first.state.loads[load].status == BUILDING_CLOCK_LOAD_CARRIED;
        }
        for (uint8_t worker = 0U; worker < first.state.worker_count; worker++) {
            saw_temporary_access |= first.state.workers[worker].rope.phase != BUILDING_CLOCK_ROPE_NONE;
            saw_clear_action |= first.state.workers[worker].state == BUILDING_CLOCK_WORKER_CLEAR_DEBRIS;
            saw_hammer_action |= first.state.workers[worker].state == BUILDING_CLOCK_WORKER_HAMMER;
            saw_inspection |= first.state.workers[worker].state == BUILDING_CLOCK_WORKER_INSPECT;
        }
        expect_true(dependency_order_is_valid(&first), "installation never precedes secured dependencies; supply can be staged early");
        if (!building_clock_simulation_transition_active(&first)) {
            completed = true;
            break;
        }
    }
    expect_true(completed, "deterministic replay reaches stable target");
    expect_true(memcmp(&first, &replay, sizeof(first)) == 0, "complete reconstruction reaches a byte-equivalent settled semantic result");
    for (building_clock_digit_lifecycle_t phase = BUILDING_CLOCK_DIGIT_CLEARING; phase <= BUILDING_CLOCK_DIGIT_COMPLETE; phase++) {
        expect_true(phases_seen[phase], "complete reconstruction visits every post-collapse lifecycle phase");
    }
    expect_true(saw_staged_load && saw_carried_load, "reconstruction exposes staged and worker-carried masonry bundles");
    expect_true(saw_temporary_access, "reconstruction installs validated temporary construction access");
    expect_true(saw_clear_action && saw_hammer_action && saw_inspection, "workers visibly clear, build, secure, and inspect the digit");
}

static void test_complete_rollovers(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0xbb67ae8584caa73b));

    building_clock_simulation_t rollover;
    prepare_transition(&rollover, &world, 14U, 59U, 15U, 0U, 6U);
    uint32_t rollover_ms = 0U;
    expect_true(run_to_stable(&rollover, &world, &rollover_ms), "14:59 to 15:00 fully reconstructs");
    expect_true(rollover.state.current_hour == 15U && rollover.state.current_minute == 0U && rollover.metrics.digits_completed == 3U, "three changed rollover digits promote independently");
    expect_true(transition_resources_clean(&rollover), "multi-digit rollover cleans transition resources");

    building_clock_simulation_t midnight;
    prepare_transition(&midnight, &world, 23U, 59U, 0U, 0U, BUILDING_CLOCK_MAX_WORKERS);
    uint32_t midnight_ms = 0U;
    expect_true(run_to_stable(&midnight, &world, &midnight_ms), "23:59 to 00:00 fully reconstructs");
    expect_true(midnight.state.current_hour == 0U && midnight.state.current_minute == 0U && midnight.metrics.digits_completed == BUILDING_CLOCK_DIGIT_COUNT,
                "midnight promotes all four rebuilt digits");
    expect_true(transition_resources_clean(&midnight), "midnight cleans jobs, loads, debris, temporary access, and assignments");
    drain_worker_egress(&midnight, &world);
    expect_true(edge_reservations_clear(&world, &midnight), "midnight leaves no edge reservation leaks after active traversals finish");
    printf("Full rollovers: 14:59->15:00 %" PRIu32 " ms; 23:59->00:00 %" PRIu32 " ms; midnight peak jobs %u loads %u falling %u debris %u\n", rollover_ms, midnight_ms, midnight.metrics.peak_job_slots,
           midnight.metrics.peak_load_slots, midnight.metrics.peak_falling_sections, midnight.metrics.peak_debris_pieces);
}

static void test_repeated_minute_transitions(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x510e527fade682d1));
    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK, "long-run simulation initializes");
    expect_true(building_clock_accidents_set_interval(&simulation, 0U), "construction-only repeated transitions disable fatal inspection jobs");
    expect_true(building_clock_simulation_set_time(&simulation, &world, 14U, 0U) == BUILDING_CLOCK_SIMULATION_OK, "long-run simulation establishes initial time");

    uint32_t maximum_transition_ms = 0U;
    uint32_t total_transition_ms = 0U;
    const uint32_t transition_count = 30U;
    for (uint32_t index = 1U; index <= transition_count; index++) {
        const uint16_t total_minutes = (uint16_t)(14U * 60U + index);
        const uint8_t hour = (uint8_t)((total_minutes / 60U) % 24U);
        const uint8_t minute = (uint8_t)(total_minutes % 60U);
        if (index % 5U == 0U) {
            simulation.state.workers[0].position = rect_center(world.digit_work_areas[3].hazard_area);
        }
        uint32_t required_lead_ms = 0U;
        expect_true(building_clock_simulation_required_transition_lead(&simulation, &world, hour, minute, &required_lead_ms) == BUILDING_CLOCK_SIMULATION_OK,
                    "long-run scheduler obtains a deterministic evacuation lead");
        expect_true(building_clock_simulation_set_time(&simulation, &world, hour, minute) == BUILDING_CLOCK_SIMULATION_OK, "long-run target is accepted after prior cleanup");
        uint32_t transition_ms = 0U;
        expect_true(run_to_stable(&simulation, &world, &transition_ms), "long-run collapse and reconstruction completes");
        expect_true(transition_resources_clean(&simulation), "long-run transition leaves reusable stable slots and no stale references");
        expect_true(simulation.state.current_hour == hour && simulation.state.current_minute == minute, "long-run target is promoted exactly");
        expect_true(required_lead_ms >= simulation.pacing.preparation_ms + simulation.pacing.minimum_evacuation_ms, "reported lead includes bounded evacuation time");
        total_transition_ms += transition_ms;
        if (transition_ms > maximum_transition_ms) {
            maximum_transition_ms = transition_ms;
        }
    }
    drain_worker_egress(&simulation, &world);
    expect_true(edge_reservations_clear(&world, &simulation), "long-run repeated transitions leave no edge reservations");
    expect_true(simulation.metrics.evacuation_failures == 0U, "long-run repeated transitions have no failed evacuation");
    printf("Repeated reconstruction: %" PRIu32 " minutes, avg %" PRIu32 " ms, max %" PRIu32 " ms, max evacuation lead %" PRIu32 " ms, completed digits %" PRIu32 ", waits %" PRIu32 "\n",
           transition_count, total_transition_ms / transition_count, maximum_transition_ms, simulation.metrics.maximum_evacuation_lead_ms, simulation.metrics.digits_completed,
           simulation.metrics.wait_events);
}

static void test_generated_world_evacuation_leads(void) {
    uint32_t maximum_lead_ms = 0U;
    uint64_t maximum_seed = 0U;
    uint8_t maximum_node = BUILDING_CLOCK_INVALID_ID;
    const uint32_t world_count = 128U;
    for (uint32_t index = 0U; index < world_count; index++) {
        const uint64_t seed = UINT64_C(0x8f1bbcdc6a5d39e9) + UINT64_C(0x9e3779b97f4a7c15) * index;
        building_clock_world_t world;
        select_test_world(&world, seed);
        building_clock_simulation_t simulation;
        expect_true(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK, "evacuation batch simulation initializes");
        expect_true(building_clock_simulation_set_time(&simulation, &world, 23U, 59U) == BUILDING_CLOCK_SIMULATION_OK, "evacuation batch initial time is established");
        for (uint8_t node = 0U; node < world.navigation.node_count; node++) {
            const building_clock_route_request_t reachability_request = {
                .start_node_id = world.worker_spawns[0].nav_node_id,
                .destination_node_id = node,
                .allow_temporary_connections = false,
                .carries_large_load = false,
                .allow_machinery_edges = false,
            };
            building_clock_route_t reachability_route;
            if (building_clock_find_route(&world, &simulation.navigation, &reachability_request, &reachability_route) != BUILDING_CLOCK_ROUTE_OK) {
                continue;
            }
            bool inside_changed_hazard = false;
            for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
                inside_changed_hazard |= point_in_rect(world.navigation.nodes[node].position, world.digit_work_areas[digit].hazard_area);
            }
            if (!inside_changed_hazard) {
                continue;
            }
            simulation.state.workers[0].current_node_id = node;
            simulation.state.workers[0].position = world.navigation.nodes[node].position;
            uint32_t required_ms = 0U;
            expect_true(building_clock_simulation_required_transition_lead(&simulation, &world, 0U, 0U, &required_ms) == BUILDING_CLOCK_SIMULATION_OK,
                        "every sampled in-hazard node has a feasible retreat lead");
            if (required_ms > maximum_lead_ms) {
                maximum_lead_ms = required_ms;
                maximum_seed = seed;
                maximum_node = node;
            }
        }
    }
    expect_true(maximum_lead_ms >= 500U, "generated-world evacuation batch observes a nonzero scheduling lead");
    printf("Evacuation lead batch: %" PRIu32 " worlds, worst %" PRIu32 " ms at seed %016" PRIx64 " node %u\n", world_count, maximum_lead_ms, maximum_seed, maximum_node);
}

static void test_visible_section_delivery_sequence(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x6a09e667f3bcc909));
    building_clock_simulation_t simulation;
    expect_true(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK, "delivery-sequence simulation initializes");
    expect_true(building_clock_simulation_set_time(&simulation, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK, "delivery-sequence initial time is set");
    expect_true(building_clock_simulation_set_time(&simulation, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK, "delivery-sequence transition starts");

    bool saw_staged = false;
    bool saw_carried = false;
    bool saw_positioning = false;
    bool saw_placed = false;
    for (uint32_t elapsed = 0U; elapsed < FULL_TRANSITION_TIMEOUT_MS && building_clock_simulation_transition_active(&simulation); elapsed += BUILDING_CLOCK_SIMULATION_QUANTUM_MS) {
        (void)building_clock_simulation_step(&simulation, &world, BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
        for (uint8_t load_id = 0U; load_id < BUILDING_CLOCK_MAX_LOADS; load_id++) {
            const building_clock_load_t* load = &simulation.state.loads[load_id];
            if (load->status != BUILDING_CLOCK_LOAD_STAGED && load->status != BUILDING_CLOCK_LOAD_CARRIED) {
                continue;
            }
            expect_true(load->digit_id < BUILDING_CLOCK_DIGIT_COUNT && load->section_id < simulation.state.digits[load->digit_id].incoming.section_count,
                        "visible construction load references its destination section");
            if (load->digit_id >= BUILDING_CLOCK_DIGIT_COUNT || load->section_id >= simulation.state.digits[load->digit_id].incoming.section_count) {
                continue;
            }
            const building_clock_section_state_t* section = &simulation.state.digits[load->digit_id].incoming.sections[load->section_id];
            saw_staged |= load->status == BUILDING_CLOCK_LOAD_STAGED && section->status == BUILDING_CLOCK_SECTION_STAGED;
            saw_carried |= load->status == BUILDING_CLOCK_LOAD_CARRIED && section->status == BUILDING_CLOCK_SECTION_IN_TRANSIT;
            if (load->status == BUILDING_CLOCK_LOAD_CARRIED && load->carrier_worker_id < simulation.state.worker_count) {
                const building_clock_worker_t* carrier = &simulation.state.workers[load->carrier_worker_id];
                int32_t distance = (int32_t)load->position.x - carrier->position.x;
                distance = distance < 0 ? -distance : distance;
                int32_t vertical = (int32_t)load->position.y - (carrier->position.y - 9);
                vertical = vertical < 0 ? -vertical : vertical;
                expect_true(distance + vertical <= 12, "worker-carried masonry bundle remains visibly attached to its carrier");
            }
            if (load->placement_progress_per_mille > 0U && load->placement_progress_per_mille < 1000U) {
                expect_true(load->position.x >= 0 && load->position.x < BUILDING_CLOCK_WORLD_WIDTH && load->position.y >= 0 && load->position.y < BUILDING_CLOCK_WORLD_HEIGHT,
                            "positioning section remains in semantic design space");
                expect_true(section->status == BUILDING_CLOCK_SECTION_IN_TRANSIT, "partly installed masonry is not marked fully placed early");
                expect_true(section->progress_per_mille == load->placement_progress_per_mille, "visible masonry growth follows bundle placement progress");
                saw_positioning = true;
            }
        }
        for (uint8_t section = 0U; section < simulation.state.digits[3].incoming.section_count; section++) {
            saw_placed |= simulation.state.digits[3].incoming.sections[section].status == BUILDING_CLOCK_SECTION_PLACED;
        }
    }
    expect_true(saw_staged && saw_carried && saw_positioning && saw_placed, "reconstruction exposes staged, carried, positioned, and placed section phases");
    expect_true(!building_clock_simulation_transition_active(&simulation) && simulation.state.current_minute == 38U, "delivery-sequence transition completes normally");
}

static void test_masonry_digit_geometry(void) {
    static const uint8_t expected_bricks[10] = {52, 33, 41, 41, 39, 49, 51, 32, 55, 51};
    const building_clock_rect_t envelope = {.x = 45, .y = BUILDING_CLOCK_DIGIT_ENVELOPE_Y, .width = BUILDING_CLOCK_DIGIT_ENVELOPE_WIDTH, .height = BUILDING_CLOCK_DIGIT_ENVELOPE_HEIGHT};
    uint16_t previous_total = 0U;
    bool differs_from_previous = false;
    for (uint8_t numeral = 0U; numeral < 10U; numeral++) {
        uint16_t total = 0U;
        for (building_clock_section_kind_t kind = BUILDING_CLOCK_SECTION_FOUNDATION; kind <= BUILDING_CLOCK_SECTION_LOWER_RIGHT_PIER; kind++) {
            building_clock_rect_t bricks[BUILDING_CLOCK_MAX_VISIBLE_BRICKS_PER_SECTION];
            const uint8_t count = building_clock_section_visible_bricks(envelope, numeral, kind, bricks);
            total = (uint16_t)(total + count);
            for (uint8_t brick = 0U; brick < count; brick++) {
                expect_true(bricks[brick].x >= envelope.x && bricks[brick].y >= envelope.y && (int32_t)bricks[brick].x + bricks[brick].width <= (int32_t)envelope.x + envelope.width &&
                                (int32_t)bricks[brick].y + bricks[brick].height <= (int32_t)envelope.y + envelope.height,
                            "visible masonry brick remains inside its digit envelope");
            }
        }
        expect_true(total >= 18U, "every numeral has a substantial bounded masonry silhouette");
        expect_true(total == expected_bricks[numeral], "local footing ownership preserves every brick of each numeral");
        if (numeral > 0U && total != previous_total) {
            differs_from_previous = true;
        }
        previous_total = total;
    }
    expect_true(differs_from_previous, "digit-specific masonry silhouettes are not one repeated segment template");
}

static void test_rope_work_and_unfinished_rollover(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x6a09e667f3bcc909));
    building_clock_simulation_t first;
    building_clock_simulation_t replay;
    prepare_transition(&first, &world, 14U, 37U, 14U, 38U, 6U);
    replay = first;
    bool saw_rope = false;
    bool saw_independent_rope = false;
    bool saw_ambient = false;
    bool interrupted = false;
    uint16_t contributing_workers = 0U;
    uint8_t peak_contributors = 0U;
    for (uint32_t ms = 0U; ms < 300000U && !interrupted; ms += 50U) {
        (void)building_clock_simulation_step(&first, &world, 50U);
        (void)building_clock_simulation_step(&replay, &world, 50U);
        expect_true(memcmp(&first, &replay, sizeof(first)) == 0, "rope work and supply replay byte-for-byte");
        uint8_t contributors = 0U;
        for (uint8_t id = 0U; id < first.state.worker_count; id++) {
            const building_clock_worker_t* worker = &first.state.workers[id];
            saw_ambient |= worker->state == BUILDING_CLOCK_WORKER_SMOKE || worker->state == BUILDING_CLOCK_WORKER_DRINK || worker->state == BUILDING_CLOCK_WORKER_REST ||
                           worker->state == BUILDING_CLOCK_WORKER_WATCH;
            if (worker->current_job_id < BUILDING_CLOCK_MAX_JOBS && worker->state != BUILDING_CLOCK_WORKER_WAIT) {
                contributors++;
                contributing_workers |= (uint16_t)(1U << id);
            }
            if (worker->rope.phase == BUILDING_CLOCK_ROPE_NONE) {
                continue;
            }
            saw_rope = true;
            bool assisted = false;
            for (uint8_t other = 0U; other < first.state.worker_count; other++) {
                assisted |= first.state.workers[other].tended_builder_id == id;
            }
            saw_independent_rope |= !assisted && worker->position.y > worker->rope.anchor.y;
            expect_true(worker->rope.platform_id < world.platform_count, "rope identifies its supporting world platform");
            const building_clock_platform_t* platform = &world.platforms[worker->rope.platform_id];
            expect_true(worker->rope.anchor.y == platform->surface_y && worker->rope.anchor.x >= platform->x_start && worker->rope.anchor.x <= platform->x_end,
                        "rope remains attached to a real overhead platform");
            expect_true(worker->position.y >= worker->rope.anchor.y, "rope worker stays below its attachment");
            if (peak_contributors >= 5U && worker->rope.phase == BUILDING_CLOCK_ROPE_WORK && worker->rope.brick_index > 0U && worker->current_job_id < BUILDING_CLOCK_MAX_JOBS &&
                first.state.jobs[worker->current_job_id].kind == BUILDING_CLOCK_JOB_PLACE_SECTION) {
                const building_clock_digit_state_t unchanged = first.state.digits[0];
                const building_clock_digit_structure_t before = first.state.digits[3].incoming;
                const building_clock_point_t position = worker->position;
                expect_true(building_clock_simulation_set_time(&first, &world, 14U, 39U) == BUILDING_CLOCK_SIMULATION_OK, "new minute interrupts unfinished rope construction");
                expect_true(building_clock_simulation_set_time(&replay, &world, 14U, 39U) == BUILDING_CLOCK_SIMULATION_OK, "replay accepts the same interruption");
                expect_true(memcmp(&unchanged, &first.state.digits[0], sizeof(unchanged)) == 0, "unchanged digit physical state is untouched");
                expect_true(first.state.workers[id].position.x == position.x && first.state.workers[id].position.y == position.y,
                            "interrupting a suspended builder never teleports the worker to the roof");
                expect_true(first.state.workers[id].rope.returning, "interrupted builder retrieves rope before routing again");
                for (uint8_t section = 0U; section < before.section_count; section++) {
                    expect_true(first.state.digits[3].outgoing.sections[section].progress_per_mille == before.sections[section].progress_per_mille,
                                "unfinished collapse retains the actual masonry prefix without completing it");
                }
                interrupted = true;
                break;
            }
        }
        if (contributors > peak_contributors) {
            peak_contributors = contributors;
        }
    }
    expect_true(saw_rope && saw_independent_rope && saw_ambient && interrupted, "sequence includes independent rope work, ambient activity, and interruption");
    expect_true(peak_contributors >= 5U, "single-digit crew has five useful simultaneous contributors");
    uint32_t recovery_ms = 0U;
    expect_true(run_to_stable(&first, &world, &recovery_ms), "interrupted construction safely collapses and reaches the latest target");
    expect_true(run_to_stable(&replay, &world, NULL), "replayed interruption finishes");
    expect_true(memcmp(&first, &replay, sizeof(first)) == 0, "unfinished rollover replay is deterministic");
    expect_true(first.state.current_minute == 39U && transition_resources_clean(&first), "obsolete jobs, loads, and sections are cleaned after rollover");
    expect_true(first.metrics.evacuation_failures == 0U, "suspended builder evacuates successfully");
    printf("Rope crew: contributors mask=%03x peak=%u, interrupted target completes in %u ms\n", contributing_workers, peak_contributors, recovery_ms);
}

static void test_coordinated_fronts_and_relief(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x6a09e667f3bcc909));
    building_clock_simulation_t simulation;
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 6U);
    uint8_t independent_fronts = 0U;
    const building_clock_digit_structure_t* plan = &simulation.state.digits[3].incoming;
    for (uint8_t section = 0U; section < plan->section_count; section++) {
        independent_fronts += plan->sections[section].dependency_mask == 0U ? 1U : 0U;
    }
    expect_true(independent_fronts >= 3U, "center footing and both side footings are independent masonry fronts");
    bool roof_delivery = false;
    bool shifted = false;
    bool parallel = false;
    uint32_t elapsed = 0U;
    while (building_clock_simulation_transition_active(&simulation) && elapsed < 180000U) {
        const uint8_t old_count = simulation.state.worker_count;
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        elapsed += 50U;
        if (simulation.state.worker_count > old_count) {
            bool at_spawn = false;
            const building_clock_worker_t* newcomer = &simulation.state.workers[old_count];
            for (uint8_t spawn = 0U; spawn < world.worker_spawn_count; spawn++) {
                at_spawn |= points_equal(newcomer->position, world.worker_spawns[spawn].position);
            }
            expect_true(at_spawn, "relief worker physically enters at a generated spawn");
        }
        uint8_t builders = 0U;
        for (uint8_t w = 0U; w < simulation.state.worker_count; w++) {
            const building_clock_worker_t* worker = &simulation.state.workers[w];
            if (worker->rope.phase == BUILDING_CLOCK_ROPE_NONE) {
                continue;
            }
            const building_clock_platform_t* roof = &world.platforms[worker->rope.platform_id];
            expect_true(worker->rope.anchor.x >= roof->x_start && worker->rope.anchor.x <= roof->x_end && worker->rope.anchor.y == roof->surface_y,
                        "travelling pulley stays attached to its actual roof");
            if (worker->position.y > worker->rope.anchor.y && !worker->rope.returning) {
                builders++;
            }
            if (worker->rope.phase == BUILDING_CLOCK_ROPE_SHIFT) {
                shifted = true;
                const int32_t reach = (int32_t)worker->position.x - worker->rope.anchor.x;
                expect_true(reach >= -12 && reach <= 12, "horizontal rope travel keeps the builder near its moving pulley");
                expect_true(!worker->rope.moved_vertically, "horizontal repositioning is not vertical rope work");
            }
            if (worker->rope.phase == BUILDING_CLOCK_ROPE_WORK) {
                const int32_t dx = (int32_t)worker->rope.work_position.x - worker->position.x;
                const int32_t dy = (int32_t)worker->rope.work_position.y - worker->position.y;
                expect_true(dx >= -12 && dx <= 12 && dy >= -12 && dy <= 12, "every placed brick remains within a suspended worker's physical arm reach");
            }
        }
        parallel |= builders >= 2U;
        for (uint8_t load_id = 0U; load_id < BUILDING_CLOCK_MAX_LOADS; load_id++) {
            const building_clock_load_t* load = &simulation.state.loads[load_id];
            if (load->status != BUILDING_CLOCK_LOAD_UNUSED) {
                expect_true(load->access_node_id < world.navigation.node_count, "supply cache has a real graph pickup node");
                roof_delivery |= load->status == BUILDING_CLOCK_LOAD_STAGED && world.navigation.nodes[load->access_node_id].position.y < BUILDING_CLOCK_DIGIT_ENVELOPE_Y;
            }
        }
        expect_true(dependency_order_is_valid(&simulation), "local support dependencies remain enforced");
    }
    expect_true(!building_clock_simulation_transition_active(&simulation) && elapsed < 100000U, "representative rebuild is substantially faster than the 196-second baseline");
    expect_true(roof_delivery && shifted && parallel, "couriers, travelling pulleys and parallel builders are exercised");
    expect_true(simulation.state.worker_count <= BUILDING_CLOCK_MAX_WORKERS, "single-digit crew remains bounded without requiring unnecessary relief");
    drain_worker_egress(&simulation, &world);
    expect_true(transition_resources_clean(&simulation), "early section readiness never recycles a plan still owned by a returning rope crew");

    select_test_world(&world, UINT64_C(0x6496e29f64d8f6c2));
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 6U);
    simulation.crew_limit = 6U;
    expect_true(run_to_stable(&simulation, &world, NULL), "narrow roof access never permanently blocks independent builders");
    expect_true(simulation.state.worker_count == 6U, "explicit fixed crew disables relief admission");

    select_test_world(&world, UINT64_C(0xe2e7cd4df0e6b95d));
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 9U);
    expect_true(run_to_stable(&simulation, &world, NULL), "three suspended fronts yield rather than deadlocking their rope lanes");
    expect_true(transition_resources_clean(&simulation), "rope-lane yielding releases jobs and kits after completion");

    prepare_transition(&simulation, &world, 23U, 59U, 0U, 0U, 6U);
    expect_true(run_to_stable(&simulation, &world, NULL), "demanding transition completes with relief");
    expect_true(simulation.metrics.relief_workers_entered > 0U && simulation.state.worker_count <= BUILDING_CLOCK_MAX_WORKERS, "useful relief is admitted for a demanding transition");
}

static void test_paired_kits_and_rope_continuity(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x6a09e667f3bcc909));
    building_clock_simulation_t simulation;
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 6U);
    bool saw_delivery_pair = false, saw_builder_pair = false, saw_continuation = false;
    bool cancelled_delivery = false, interrupted_builder = false;
    while (building_clock_simulation_transition_active(&simulation) && simulation.state.elapsed_ms < FULL_TRANSITION_TIMEOUT_MS) {
        const building_clock_simulation_t before = simulation;
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        for (uint8_t w = 0U; w < simulation.state.worker_count; w++) {
            const building_clock_worker_t* builder = &simulation.state.workers[w];
            if (builder->current_job_id >= BUILDING_CLOCK_MAX_JOBS) {
                continue;
            }
            expect_true(builder->tended_builder_id == BUILDING_CLOCK_INVALID_ID || builder->current_job_id == BUILDING_CLOCK_INVALID_ID, "optional tending never owns or blocks useful work");
        }
        for (uint8_t id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++) {
            const building_clock_load_t* load = &simulation.state.loads[id];
            if (load->status == BUILDING_CLOCK_LOAD_UNUSED || load->companion_load_id >= BUILDING_CLOCK_MAX_LOADS) {
                continue;
            }
            const building_clock_load_t* companion = &simulation.state.loads[load->companion_load_id];
            expect_true(load->companion_load_id != id && companion->companion_load_id == BUILDING_CLOCK_INVALID_ID, "paired kits never alias or form chains");
            expect_true(companion->digit_id == load->digit_id && companion->section_id != load->section_id && companion->status == load->status, "two kits retain distinct valid section ownership");
            if (load->status != BUILDING_CLOCK_LOAD_CARRIED || load->carrier_worker_id >= simulation.state.worker_count) {
                continue;
            }
            expect_true(companion->carrier_worker_id == load->carrier_worker_id, "both kits remain attached to the same actual courier or builder");
            const building_clock_worker_t* worker = &simulation.state.workers[load->carrier_worker_id];
            const building_clock_job_t* job = &simulation.state.jobs[worker->current_job_id];
            if (job->kind == BUILDING_CLOCK_JOB_STAGE_MATERIAL) {
                saw_delivery_pair = true;
                if (!cancelled_delivery) {
                    building_clock_simulation_t cancelled = simulation;
                    expect_true(building_clock_simulation_cancel_job(&cancelled, &world, worker->current_job_id) == BUILDING_CLOCK_SIMULATION_OK, "paired delivery can be cancelled");
                    expect_true(cancelled.state.loads[id].status == BUILDING_CLOCK_LOAD_UNUSED && cancelled.state.loads[load->companion_load_id].status == BUILDING_CLOCK_LOAD_UNUSED,
                                "cancelled delivery frees both load slots");
                    expect_true(job_references_clear(&cancelled, worker->current_job_id), "cancelled paired delivery clears both section owners");
                    expect_true(run_to_stable(&cancelled, &world, NULL) && transition_resources_clean(&cancelled), "cancelled kits can be supplied again without stale slots");
                    cancelled_delivery = true;
                }
            } else if (worker->rope.phase != BUILDING_CLOCK_ROPE_NONE && worker->position.y > worker->rope.anchor.y) {
                saw_builder_pair = true;
                expect_true(companion->placement_progress_per_mille == 0U, "next kit is not installed before its supports are secured");
                if (!interrupted_builder) {
                    building_clock_simulation_t interrupted = simulation;
                    expect_true(building_clock_simulation_set_time(&interrupted, &world, 14U, 39U) == BUILDING_CLOCK_SIMULATION_OK, "unfinished rollover interrupts a builder carrying two kits");
                    expect_true(run_to_stable(&interrupted, &world, NULL) && transition_resources_clean(&interrupted), "paired-kit rollover evacuates safely and releases all ownership");
                    expect_true(interrupted.metrics.evacuation_failures == 0U, "paired load never prevents safe evacuation");
                    interrupted_builder = true;
                }
            }
        }
        if (simulation.metrics.chained_rope_sections > before.metrics.chained_rope_sections) {
            saw_continuation = true;
            for (uint8_t w = 0U; w < simulation.state.worker_count; w++) {
                const building_clock_worker_t* old = &before.state.workers[w];
                const building_clock_worker_t* current = &simulation.state.workers[w];
                if (old->rope.phase == BUILDING_CLOCK_ROPE_WORK && current->current_job_id != old->current_job_id && current->rope.phase != BUILDING_CLOCK_ROPE_NONE) {
                    expect_true(points_equal(old->position, current->position) && points_equal(old->rope.anchor, current->rope.anchor), "continuing a front never teleports the worker or rope");
                    expect_true(old->carried_load_id == current->carried_load_id && current->carried_load_id < BUILDING_CLOCK_MAX_LOADS, "continued work uses the kit already physically carried");
                    expect_true(job_references_clear(&simulation, old->current_job_id), "completed section job releases ownership before slot recycling");
                    expect_true(old->rope.platform_id == current->rope.platform_id, "independent continuation retains the same real roof support");
                }
            }
        }
        expect_true(dependency_order_is_valid(&simulation), "paired construction preserves real support dependencies");
    }
    expect_true(saw_delivery_pair && saw_builder_pair && saw_continuation && cancelled_delivery && interrupted_builder,
                "fixture exercises paired supply, suspended continuation, cancellation and rollover");
    expect_true(!building_clock_simulation_transition_active(&simulation) && transition_resources_clean(&simulation), "paired-kit project completes without resource leaks");
}

static void test_solo_rope_builder(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0x6a09e667f3bcc909));
    building_clock_simulation_t simulation;
    prepare_transition(&simulation, &world, 14U, 37U, 14U, 38U, 1U);
    simulation.crew_limit = 1U;
    bool descended = false, ascended = false, shifted = false;
    for (uint32_t ms = 0U; ms < FULL_TRANSITION_TIMEOUT_MS && building_clock_simulation_transition_active(&simulation); ms += 50U) {
        (void)building_clock_simulation_step(&simulation, &world, 50U);
        const building_clock_worker_t* worker = &simulation.state.workers[0];
        descended |= worker->rope.phase == BUILDING_CLOCK_ROPE_DESCEND && worker->rope.moved_vertically;
        ascended |= worker->rope.phase == BUILDING_CLOCK_ROPE_ASCEND && worker->rope.moved_vertically;
        shifted |= worker->rope.phase == BUILDING_CLOCK_ROPE_SHIFT;
        expect_true(worker->tended_builder_id == BUILDING_CLOCK_INVALID_ID, "solo worker never waits for or tends another worker");
        expect_true(dependency_order_is_valid(&simulation), "solo construction retains actual support ordering");
    }
    expect_true(descended && ascended && shifted, "one worker lowers, repositions and retrieves their own rope");
    expect_true(!building_clock_simulation_transition_active(&simulation) && simulation.state.worker_count == 1U && transition_resources_clean(&simulation),
                "one independent worker supplies and completes a whole digit without a tender or relief");
}

static void test_consecutive_unfinished_minutes(void) {
    building_clock_world_t world;
    select_test_world(&world, UINT64_C(0xbb67ae8584caa73b));
    building_clock_simulation_t first;
    building_clock_simulation_t replay;
    prepare_transition(&first, &world, 23U, 58U, 23U, 59U, 6U);
    replay = first;
    uint16_t time = 1439U;
    uint32_t unfinished_updates = 0U;
    for (uint8_t minute = 0U; minute < 12U; minute++) {
        for (uint32_t ms = 0U; ms < 60000U; ms += 50U) {
            (void)building_clock_simulation_step(&first, &world, 50U);
            (void)building_clock_simulation_step(&replay, &world, 50U);
        }
        unfinished_updates += building_clock_simulation_transition_active(&first) ? 1U : 0U;
        time = (uint16_t)((time + 1U) % 1440U);
        const building_clock_digit_state_t previous[4] = {first.state.digits[0], first.state.digits[1], first.state.digits[2], first.state.digits[3]};
        expect_true(building_clock_simulation_set_time(&first, &world, (uint8_t)(time / 60U), (uint8_t)(time % 60U)) == BUILDING_CLOCK_SIMULATION_OK,
                    "wall-clock minute is accepted regardless of project completion");
        expect_true(building_clock_simulation_set_time(&replay, &world, (uint8_t)(time / 60U), (uint8_t)(time % 60U)) == BUILDING_CLOCK_SIMULATION_OK, "replay accepts each minute");
        for (uint8_t digit = 0U; digit < 4U; digit++) {
            if (previous[digit].target_digit == first.state.digits[digit].target_digit) {
                expect_true(memcmp(&previous[digit], &first.state.digits[digit], sizeof(previous[digit])) == 0, "unchanged unfinished projects keep their work and ownership");
            }
        }
        if (memcmp(&first, &replay, sizeof(first)) != 0) {
            const unsigned char* a = (const unsigned char*)&first;
            const unsigned char* b = (const unsigned char*)&replay;
            for (size_t offset = 0U; offset < sizeof(first); offset++) {
                if (a[offset] != b[offset]) {
                    fprintf(stderr, "Replay first differs at byte %zu: %u vs %u (minute %u)\n", offset, a[offset], b[offset], minute);
                    break;
                }
            }
        }
        expect_true(memcmp(&first, &replay, sizeof(first)) == 0, "consecutive minute sequence replays exactly");
        expect_true(first.state.used_job_slot_count <= BUILDING_CLOCK_MAX_JOBS && first.state.used_load_slot_count <= BUILDING_CLOCK_MAX_LOADS &&
                        first.state.used_debris_slot_count <= BUILDING_CLOCK_MAX_DEBRIS_PIECES,
                    "repeated rollover remains bounded");
    }
    expect_true(unfinished_updates > 0U, "long-run test actually interrupts ongoing construction");
    expect_true(run_to_stable(&first, &world, NULL), "latest target can finish after repeated interruptions");
    expect_true(transition_resources_clean(&first) && first.metrics.evacuation_failures == 0U, "repeated unfinished minutes leave no transition resource leaks");
    printf("Unfinished minutes: 12 updates, %u during active work, peak jobs=%u loads=%u debris=%u\n", unfinished_updates, first.metrics.peak_job_slots, first.metrics.peak_load_slots,
           first.metrics.peak_debris_pieces);
}

int main(void) {
    test_single_digit_and_determinism();
    test_multi_digit_and_midnight();
    test_falling_sections_land_coherently();
    test_individual_brick_collapse();
    test_falling_visuals_survive_new_target();
    test_brick_sampler_duration_bounds();
    test_worker_interruption();
    test_long_run_transition_batch();
    test_complete_reconstruction_cycle();
    test_full_replay_and_dependency_order();
    test_complete_rollovers();
    test_repeated_minute_transitions();
    test_generated_world_evacuation_leads();
    test_visible_section_delivery_sequence();
    test_masonry_digit_geometry();
    test_rope_work_and_unfinished_rollover();
    test_coordinated_fronts_and_relief();
    test_paired_kits_and_rope_continuity();
    test_solo_rope_builder();
    test_consecutive_unfinished_minutes();

    if (failures != 0U) {
        fprintf(stderr, "%u Building Clock transition test(s) failed\n", failures);
        return 1;
    }
    puts("Building Clock transition tests passed");
    return 0;
}
