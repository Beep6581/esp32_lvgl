#include "building_clock_clock.h"
#include "building_clock_generator.h"
#include "building_clock_scene.h"
#include "building_clock_world_selection.h"

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef NDEBUG
#error "Clock tests require assertions"
#endif

static const uint64_t seeds[] = {UINT64_C(0x2827ef2c6643fe98), UINT64_C(0x44b05394719c3d48), UINT64_C(0x6a09e667f3bcc909), UINT64_C(0x811f470770313572), UINT64_C(0xa678d9daf251c133)};
static building_clock_world_t world;
static building_clock_simulation_t simulation, replay;
static building_clock_clock_t wall, replay_wall;
static building_clock_scene_snapshot_t scene;
static uint64_t cancellation_started[BUILDING_CLOCK_MAX_WORKERS];

static int64_t epoch(unsigned year, unsigned month, unsigned day, unsigned hour, unsigned minute, unsigned second) {
    const building_clock_local_time_t local = {
        .date = {.year = (uint16_t)year, .month = (uint8_t)month, .day = (uint8_t)day}, .hour = (uint8_t)hour, .minute = (uint8_t)minute, .second = (uint8_t)second};
    int64_t result;
    assert(building_clock_epoch_ms(&local, 0, &result));
    return result;
}

static void setup(uint64_t seed, int64_t utc, int32_t offset) {
    const building_clock_world_selection_result_t result = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(result.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || result.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    memset(&wall, 0, sizeof(wall));
    memset(cancellation_started, 0, sizeof(cancellation_started));
    assert(building_clock_clock_sync(&wall, &simulation, &world, utc, offset) == BUILDING_CLOCK_SIMULATION_OK);
}

static void invariants(void) {
    assert(building_clock_scene_capture(&world, &simulation, &scene) == BUILDING_CLOCK_SCENE_OK);
    uint64_t rubble = simulation.state.used_debris_slot_count + simulation.metrics.rubble_sacks_recovered;
    for (unsigned bay = 0U; bay < world.debris_bay_count; bay++)
        rubble += simulation.state.recovery_sacks[bay] + (simulation.state.recovery_chutes[bay].carrying_sack ? 1U : 0U);
    for (unsigned cart = 0U; cart < simulation.state.cart_count; cart++)
        rubble += simulation.state.carts[cart].rubble_sacks;
    assert(rubble == simulation.metrics.debris_created);
    unsigned jobs = 0U, loads = 0U;
    for (unsigned j = 0U; j < BUILDING_CLOCK_MAX_JOBS; j++) {
        const building_clock_job_t* job = &simulation.state.jobs[j];
        jobs += job->status != BUILDING_CLOCK_JOB_UNUSED;
        if (job->reserved_worker_id != BUILDING_CLOCK_INVALID_ID && job->status == BUILDING_CLOCK_JOB_ACTIVE)
            assert(simulation.state.workers[job->reserved_worker_id].current_job_id == j);
    }
    for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++) {
        const building_clock_load_t* load = &simulation.state.loads[id];
        loads += load->status != BUILDING_CLOCK_LOAD_UNUSED;
        if (load->status == BUILDING_CLOCK_LOAD_CARRIED) {
            assert(load->carrier_worker_id < simulation.state.worker_count);
            const uint8_t first = simulation.state.workers[load->carrier_worker_id].carried_load_id;
            assert(first < BUILDING_CLOCK_MAX_LOADS && (first == id || simulation.state.loads[first].companion_load_id == id));
        }
    }
    assert(jobs == simulation.state.used_job_slot_count && loads == simulation.state.used_load_slot_count);
    for (unsigned w = 0U; w < simulation.state.worker_count; w++) {
        const building_clock_worker_t* worker = &simulation.state.workers[w];
        bool cancelling = false;
        if (worker->current_job_id != BUILDING_CLOCK_INVALID_ID) {
            assert(worker->current_job_id < BUILDING_CLOCK_MAX_JOBS);
            const building_clock_job_t* job = &simulation.state.jobs[worker->current_job_id];
            cancelling = job->status == BUILDING_CLOCK_JOB_CANCELLED && worker->recovery_recalled;
            assert(job->reserved_worker_id == w && (job->status == BUILDING_CLOCK_JOB_ACTIVE || cancelling));
        }
        if (cancelling) {
            if (cancellation_started[w] == 0U)
                cancellation_started[w] = simulation.state.elapsed_ms;
            /* A cancelled traveller may finish only its current generated
             * edge, never retain a terminal job while starting another route. */
            assert(simulation.state.elapsed_ms - cancellation_started[w] <= (uint64_t)BUILDING_CLOCK_WORLD_HEIGHT * 20U + 1000U);
        } else {
            cancellation_started[w] = 0U;
        }
    }
    assert(simulation.metrics.evacuation_failures == 0U);
}

static void advance(unsigned ms, bool compare) {
    assert(ms <= 1000U);
    for (unsigned done = 0U; done < ms;) {
        const unsigned delta = ms - done < 50U ? ms - done : 50U;
        assert(building_clock_clock_step(&wall, &simulation, &world, delta).status == BUILDING_CLOCK_SIMULATION_OK);
        done += delta;
    }
    if (compare) {
        assert(building_clock_clock_step(&replay_wall, &replay, &world, ms).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
        assert(memcmp(&wall, &replay_wall, sizeof(wall)) == 0);
    }
    invariants();
}

static unsigned pending_sacks(void) {
    unsigned pending = simulation.state.used_debris_slot_count;
    for (unsigned bay = 0U; bay < world.debris_bay_count; bay++)
        pending += simulation.state.recovery_sacks[bay] + (simulation.state.recovery_chutes[bay].carrying_sack ? 1U : 0U);
    for (unsigned cart = 0U; cart < simulation.state.cart_count; cart++)
        pending += simulation.state.carts[cart].rubble_sacks;
    return pending;
}

static void test_calendar(void) {
    building_clock_local_time_t local;
    assert(epoch(1970, 1, 1, 0, 0, 0) == 0);
    assert(building_clock_local_time(-1, 0, &local) && local.date.year == 1969U && local.date.month == 12U && local.date.day == 31U && local.millisecond == 999U);
    assert(building_clock_local_time(0, 0, &local) && local.date.weekday == 4U);
    assert(building_clock_local_time(epoch(1984, 10, 26, 0, 0, 0), 0, &local) && local.date.weekday == 5U);
    for (unsigned year = 1U; year <= 9999U; year += 19U) {
        const int64_t value = epoch(year, 12, 31, 23, 59, 59);
        assert(building_clock_local_time(value, 0, &local) && local.date.year == year && local.date.month == 12U && local.date.day == 31U && local.hour == 23U);
    }
    assert(building_clock_local_time(epoch(2000, 2, 28, 23, 59, 59) + 1000, 0, &local) && local.date.day == 29U);
    assert(building_clock_local_time(epoch(2100, 2, 28, 23, 59, 59) + 1000, 0, &local) && local.date.month == 3U && local.date.day == 1U);
    local.date = (building_clock_date_t){.year = 2100U, .month = 2U, .day = 29U};
    int64_t value;
    assert(!building_clock_epoch_ms(&local, 0, &value));
    assert(!building_clock_local_time(INT64_MAX, 0, &local) && !building_clock_local_time(INT64_MIN, 0, &local));
    assert(!building_clock_local_time(0, 1, &local) && !building_clock_local_time(0, 19 * 3600, &local));
}

static void test_preparation_and_corrections(void) {
    setup(seeds[4], epoch(2024, 2, 29, 14, 37, 40), 0);
    replay = simulation;
    replay_wall = wall;
    for (unsigned second = 0U; second < 19U; second++) {
        advance(1000U, true);
        assert(simulation.state.target_minute == 37U && simulation.metrics.debris_created == 0U && simulation.state.falling_section_count == 0U);
        assert(simulation.state.digits[3].outgoing.numeral == 7U && simulation.state.digits[3].lifecycle == BUILDING_CLOCK_DIGIT_STABLE);
    }
    assert(simulation.state.used_load_slot_count > 0U && simulation.metrics.jobs_started > 0U);
    advance(1000U, true);
    assert(simulation.state.target_minute == 38U && simulation.state.date.day == 29U);
    for (unsigned i = 0U; i < 120U; i++) {
        advance(1000U, true);
        if (i % 7U == 0U) {
            const int64_t next = epoch(2024, 2, 29, 14, i % 2U == 0U ? 37U : 48U, 45U);
            assert(building_clock_clock_sync(&wall, &simulation, &world, next, 0) == BUILDING_CLOCK_SIMULATION_OK);
            assert(building_clock_clock_sync(&replay_wall, &replay, &world, next, 0) == BUILDING_CLOCK_SIMULATION_OK);
        }
    }
    /* A fixed-target drain is diagnostic only, never used in normal ticking. */
    building_clock_simulation_cancel_forecast(&simulation, &world);
    for (unsigned second = 0U; second < 600U; second++)
        assert(building_clock_simulation_step(&simulation, &world, 1000U).status == BUILDING_CLOCK_SIMULATION_OK);
    invariants();
    assert(!building_clock_simulation_transition_active(&simulation));
}

static void test_midnight_and_dst(void) {
    setup(seeds[1], epoch(2024, 2, 28, 23, 59, 59), 0);
    advance(1000U, false);
    assert(simulation.state.date.day == 29U && simulation.state.target_hour == 0U && simulation.state.target_minute == 0U);
    const int64_t cases[] = {epoch(2026, 3, 29, 0, 59, 40), epoch(2026, 10, 25, 0, 59, 40)};
    for (unsigned i = 0U; i < 2U; i++) {
        const int32_t from = i == 0U ? 3600 : 7200, to = i == 0U ? 7200 : 3600;
        setup(seeds[i], cases[i], from);
        assert(building_clock_clock_schedule_offset(&wall, cases[i] + 20000, to));
        replay = simulation;
        replay_wall = wall;
        for (unsigned second = 0U; second < 20U; second++)
            advance(1000U, true);
        assert(wall.utc_offset_seconds == to && simulation.state.target_hour == (i == 0U ? 3U : 2U) && simulation.state.target_minute == 0U);
        assert(simulation.metrics.clock_changes_started == 1U);
    }
    setup(seeds[0], epoch(2025, 12, 31, 23, 59, 59) + 987, 0);
    advance(12U, false);
    assert(simulation.state.target_hour == 23U);
    advance(1U, false);
    assert(simulation.state.date.year == 2026U && simulation.state.date.month == 1U && simulation.state.target_hour == 0U);
    const uint64_t elapsed = simulation.state.elapsed_ms;
    const int64_t utc = wall.utc_ms;
    const building_clock_simulation_step_result_t result = building_clock_clock_step(&wall, &simulation, &world, 2500U);
    assert(result.status == BUILDING_CLOCK_SIMULATION_DELTA_CLAMPED && result.processed_ms == 1000U && result.unconsumed_ms == 1500U);
    assert(simulation.state.elapsed_ms == elapsed + 1000U && wall.utc_ms == utc + 1000);
    setup(seeds[0], epoch(2025, 12, 31, 23, 59, 59) + 987, 0);
    replay = simulation;
    replay_wall = wall;
    advance(1000U, true);
}

static void test_forecast_during_real_work(void) {
    setup(seeds[4], epoch(2026, 12, 2, 14, 37, 40), 0);
    bool carrying = false;
    for (unsigned ms = 0U; ms < 19000U && !carrying; ms += 50U) {
        advance(50U, false);
        for (unsigned w = 0U; w < simulation.state.worker_count; w++)
            carrying |= simulation.state.workers[w].carried_load_id < BUILDING_CLOCK_MAX_LOADS;
    }
    assert(carrying);
    building_clock_point_t positions[BUILDING_CLOCK_MAX_WORKERS], kits[BUILDING_CLOCK_MAX_LOADS];
    for (unsigned w = 0U; w < simulation.state.worker_count; w++)
        positions[w] = simulation.state.workers[w].position;
    for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++)
        kits[id] = simulation.state.loads[id].position;
    assert(building_clock_clock_sync(&wall, &simulation, &world, epoch(2026, 12, 2, 14, 37, 41), 0) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_clock_sync(&wall, &simulation, &world, epoch(2026, 12, 2, 14, 37, 30), 0) == BUILDING_CLOCK_SIMULATION_OK);
    assert(!simulation.state.preparation.active);
    for (unsigned w = 0U; w < simulation.state.worker_count; w++)
        assert(memcmp(&positions[w], &simulation.state.workers[w].position, sizeof(positions[w])) == 0);
    for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++)
        assert(memcmp(&kits[id], &simulation.state.loads[id].position, sizeof(kits[id])) == 0);
    bool rope_work = false;
    for (unsigned ms = 0U; ms < 65000U && !rope_work; ms += 50U) {
        advance(50U, false);
        for (unsigned w = 0U; w < simulation.state.worker_count; w++)
            rope_work |= simulation.state.workers[w].rope.phase == BUILDING_CLOCK_ROPE_WORK;
    }
    assert(rope_work && simulation.state.target_minute == 38U);
    const uint64_t boundary = simulation.state.elapsed_ms + 20000U;
    const uint32_t rubble_before = simulation.metrics.debris_created;
    assert(building_clock_simulation_forecast(&simulation, &world, 14U, 39U, boundary) == BUILDING_CLOCK_SIMULATION_OK);
    while (simulation.state.elapsed_ms + 50U < boundary) {
        assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(simulation.state.target_minute == 38U && simulation.metrics.debris_created == rubble_before);
        invariants();
    }
    assert(simulation.state.preparation.evacuating_mask != 0U);
    assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
    assert(simulation.state.target_minute == 39U && simulation.state.digits[3].outgoing.numeral == 8U);
    for (unsigned second = 0U; second < 180U; second++) {
        assert(building_clock_simulation_step(&simulation, &world, 1000U).status == BUILDING_CLOCK_SIMULATION_OK);
        invariants();
    }
    assert(!building_clock_simulation_transition_active(&simulation));
}

static void continuous(unsigned minutes, bool preparation) {
    for (unsigned family = 0U; family < 5U; family++) {
        setup(seeds[family], epoch(2026, 12, 31, 23, 58, 0), 0);
        wall.preparation_enabled = preparation;
        replay = simulation;
        replay_wall = wall;
        unsigned single = 0U, stable = 0U, recognized = 0U;
        unsigned changes = 0U;
        uint64_t changed_at[4] = {0};
        bool seen_stable = false, seen_recognized = false;
        uint8_t previous[4] = {2, 3, 5, 8};
        for (unsigned second = 1U; second <= minutes * 60U; second++) {
            advance(1000U, true);
            if (second % 60U == 0U) {
                if (changes == 1U) {
                    single++;
                    stable += seen_stable;
                    recognized += seen_recognized;
                }
                changes = 0U;
                for (unsigned d = 0U; d < 4U; d++) {
                    if (previous[d] != simulation.state.digits[d].target_digit)
                        changed_at[d] = simulation.state.elapsed_ms;
                    changes += previous[d] != simulation.state.digits[d].target_digit;
                    previous[d] = simulation.state.digits[d].target_digit;
                }
                seen_stable = seen_recognized = false;
            } else {
                seen_stable |= !building_clock_simulation_transition_active(&simulation);
                bool ready = true;
                for (unsigned d = 0U; d < 4U; d++) {
                    const building_clock_digit_lifecycle_t phase = simulation.state.digits[d].lifecycle;
                    ready &= phase == BUILDING_CLOCK_DIGIT_STABLE || phase >= BUILDING_CLOCK_DIGIT_RECOGNIZABLE;
                }
                seen_recognized |= ready;
            }
            for (unsigned d = 0U; d < 4U; d++)
                assert(simulation.state.digits[d].lifecycle == BUILDING_CLOCK_DIGIT_STABLE || simulation.state.elapsed_ms - changed_at[d] <= 300000U);
        }
        printf("CLOCK family=%u minutes=%u stable=%u/%u recognizable=%u/%u sections=%u staged=%u evacuated=%u cancelled=%u jobs=%u loads=%u sizes=%zu/%zu/%zu\n", family, minutes, stable, single,
               recognized, single, simulation.metrics.sections_secured, simulation.metrics.sections_staged, simulation.metrics.workers_evacuated, simulation.metrics.jobs_cancelled,
               simulation.state.used_job_slot_count, simulation.state.used_load_slot_count, sizeof(simulation), sizeof(wall), sizeof(scene));
        /* Explicitly hold the final target, without resetting or forcing it,
         * to distinguish in-flight end-of-day work from leaked ownership. */
        building_clock_simulation_cancel_forecast(&simulation, &world);
        building_clock_simulation_cancel_forecast(&replay, &world);
        unsigned drain = 0U;
        while (drain < 600U && (building_clock_simulation_transition_active(&simulation) || simulation.state.used_job_slot_count > 0U || pending_sacks() > 0U)) {
            assert(building_clock_simulation_step(&simulation, &world, 1000U).status == BUILDING_CLOCK_SIMULATION_OK);
            assert(building_clock_simulation_step(&replay, &world, 1000U).status == BUILDING_CLOCK_SIMULATION_OK);
            assert(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
            invariants();
            drain++;
        }
        assert(!building_clock_simulation_transition_active(&simulation) && simulation.state.used_job_slot_count == 0U && pending_sacks() == 0U);
        assert(simulation.state.used_temp_structure_slot_count == 0U && simulation.metrics.transition_capacity_delays == 0U);
        for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++) {
            const building_clock_load_t* load = &simulation.state.loads[id];
            assert(load->status == BUILDING_CLOCK_LOAD_UNUSED || (load->status == BUILDING_CLOCK_LOAD_LANDED && load->digit_id == BUILDING_CLOCK_INVALID_ID &&
                                                                  load->carrier_worker_id == BUILDING_CLOCK_INVALID_ID && load->machinery_kind == BUILDING_CLOCK_MACHINERY_NONE));
        }
        printf("CLOCK_DRAIN family=%u seconds=%u unclaimed-cache-kits=%u recovered=%u created=%u route-failures=%u\n", family, drain, simulation.state.used_load_slot_count,
               simulation.metrics.rubble_sacks_recovered, simulation.metrics.debris_created, simulation.metrics.route_failures);
    }
}

static void benchmark(void) {
    static const unsigned from_minute[] = {37U, 31U, 38U, 59U, 59U};
    static struct {
        uint32_t full[128], recognizable[128];
        uint64_t full_sum, recognizable_sum;
        unsigned count, within_minute, staged;
    } timing[2][5][3];
    for (unsigned prepared = 0U; prepared < 2U; prepared++) {
        for (unsigned root = 0U; root < 37U; root++) {
            const uint64_t seed = root < 32U ? UINT64_C(0x6a09e667f3bcc909) + root * UINT64_C(0x9e3779b97f4a7c15) : seeds[root - 32U];
            for (unsigned scenario = 0U; scenario < 5U; scenario++) {
                setup(seed, epoch(2026, 12, 31, scenario == 4U ? 23U : 14U, from_minute[scenario], 40U), 0);
                wall.preparation_enabled = prepared != 0U;
                for (unsigned i = 0U; i < 20U; i++)
                    advance(1000U, false);
                const unsigned boundary_staged = simulation.metrics.sections_staged;
                unsigned ms = 0U, recognizable = 0U;
                /* Isolate one transition, holding its target exactly as the
                 * established throughput benchmark does. Continuous tests
                 * separately include preparation of the following minute. */
                while (building_clock_simulation_transition_active(&simulation) && ms < 600000U) {
                    assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
                    ms += 50U;
                    bool ready = true;
                    for (unsigned d = 0U; d < 4U; d++) {
                        const building_clock_digit_lifecycle_t phase = simulation.state.digits[d].lifecycle;
                        ready &= phase == BUILDING_CLOCK_DIGIT_STABLE || phase >= BUILDING_CLOCK_DIGIT_RECOGNIZABLE;
                    }
                    if (ready && recognizable == 0U)
                        recognizable = ms;
                }
                invariants();
                assert(!building_clock_simulation_transition_active(&simulation) && recognizable > 0U);
                const unsigned family = world.topology_family, kind = scenario < 3U ? 0U : scenario - 2U;
                const unsigned n = timing[prepared][family][kind].count++;
                assert(n < 128U);
                timing[prepared][family][kind].full[n] = ms;
                timing[prepared][family][kind].recognizable[n] = recognizable;
                timing[prepared][family][kind].full_sum += ms;
                timing[prepared][family][kind].recognizable_sum += recognizable;
                timing[prepared][family][kind].within_minute += ms <= 60000U;
                timing[prepared][family][kind].staged += boundary_staged;
            }
        }
    }
    for (unsigned mode = 0U; mode < 2U; mode++)
        for (unsigned family = 0U; family < 5U; family++)
            for (unsigned kind = 0U; kind < 3U; kind++) {
                const unsigned count = timing[mode][family][kind].count;
                for (unsigned i = 0U; i < count; i++)
                    for (unsigned j = i + 1U; j < count; j++) {
                        if (timing[mode][family][kind].full[j] < timing[mode][family][kind].full[i]) {
                            const uint32_t temporary = timing[mode][family][kind].full[i];
                            timing[mode][family][kind].full[i] = timing[mode][family][kind].full[j];
                            timing[mode][family][kind].full[j] = temporary;
                        }
                    }
                printf("TIMING prepared=%u family=%u kind=%u n=%u <=60=%u recognizable-mean=%" PRIu64 "ms full-mean=%" PRIu64 "ms full-p90=%ums max=%ums kits-at-boundary=%.2f\n", mode, family, kind,
                       count, timing[mode][family][kind].within_minute, timing[mode][family][kind].recognizable_sum / count, timing[mode][family][kind].full_sum / count,
                       timing[mode][family][kind].full[(count * 9U + 9U) / 10U - 1U], timing[mode][family][kind].full[count - 1U], (double)timing[mode][family][kind].staged / count);
            }
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IONBF, 0U);
    if (argc > 1 && strcmp(argv[1], "--benchmark") == 0) {
        benchmark();
        return 0;
    }
    test_calendar();
    test_preparation_and_corrections();
    test_midnight_and_dst();
    test_forecast_during_real_work();
    unsigned minutes = argc > 1 ? (unsigned)strtoul(argv[1], NULL, 0) : 10U;
    assert(minutes > 0U && minutes <= 10080U);
    continuous(minutes, argc < 3 || strcmp(argv[2], "off") != 0);
    return 0;
}
