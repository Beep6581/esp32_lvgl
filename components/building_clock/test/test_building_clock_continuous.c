#include "building_clock_accidents.h"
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
#error "Continuous tests require assertions"
#endif

/* Host diagnostics only. Never reset a live simulation between minute inputs. */
static building_clock_world_t world;
static building_clock_simulation_t simulation, replay;
static building_clock_scene_snapshot_t scene;
static uint64_t root_seed;
static bool profile_quanta;
static struct {
    uint64_t calls, ticks, histogram[128];
    clock_t peak;
    uint64_t peak_ms;
    unsigned temporary, sacks, returned_kits;
} observed;

static void dump(void) {
    fprintf(stderr, "seed=%016" PRIx64 " family=%u elapsed=%" PRIu64 " jobs=%u loads=%u debris=%u temporary=%u\n", root_seed, world.topology_family, simulation.state.elapsed_ms,
            simulation.state.used_job_slot_count, simulation.state.used_load_slot_count, simulation.state.used_debris_slot_count, simulation.state.used_temp_structure_slot_count);
    for (unsigned d = 0; d < 4; d++) {
        const building_clock_digit_state_t* digit = &simulation.state.digits[d];
        fprintf(stderr, "digit%u current=%u target=%u phase=%u sections:", d, digit->current_digit, digit->target_digit, digit->lifecycle);
        for (unsigned section = 0; section < digit->incoming.section_count; section++)
            fprintf(stderr, " %u/j%u", digit->incoming.sections[section].status, digit->incoming.sections[section].assigned_job_id);
        fputc('\n', stderr);
    }
    for (unsigned w = 0; w < simulation.state.worker_count; w++) {
        const building_clock_worker_t* worker = &simulation.state.workers[w];
        fprintf(stderr, "worker%u presence=%u state=%u job=%u pos=%d,%d node=%u edge=%u dest=%u purpose=%u rope=%u load=%u debris=%u\n", w, worker->presence, worker->state, worker->current_job_id,
                worker->position.x, worker->position.y, worker->current_node_id, worker->reserved_edge_id, worker->destination_node_id, worker->route_purpose, worker->rope.phase,
                worker->carried_load_id, worker->carried_debris_id);
    }
    for (unsigned j = 0; j < BUILDING_CLOCK_MAX_JOBS; j++) {
        const building_clock_job_t* job = &simulation.state.jobs[j];
        if (job->status != BUILDING_CLOCK_JOB_UNUSED)
            fprintf(stderr, "job%u kind=%u status=%u owner=%u subject=%u/%u d%u/s%u source=%u target=%u\n", j, job->kind, job->status, job->reserved_worker_id, job->subject.kind,
                    job->subject.object_id, job->subject.digit_id, job->subject.section_id, job->source_node_id, job->target_node_id);
    }
}

#define CHECK(condition)                                                                                                                                                                               \
    do {                                                                                                                                                                                               \
        if (!(condition)) {                                                                                                                                                                            \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition);                                                                                                                               \
            dump();                                                                                                                                                                                    \
            exit(1);                                                                                                                                                                                   \
        }                                                                                                                                                                                              \
    } while (0)

static bool live(const building_clock_job_t* job) {
    return job->status != BUILDING_CLOCK_JOB_UNUSED && job->status != BUILDING_CLOCK_JOB_COMPLETE && job->status != BUILDING_CLOCK_JOB_CANCELLED;
}

static unsigned pending_recovery(void) {
    unsigned pending = 0U;
    for (unsigned bay = 0U; bay < world.debris_bay_count; bay++) {
        pending += simulation.state.recovery_sacks[bay];
        pending += simulation.state.recovery_chutes[bay].carrying_sack ? 1U : 0U;
    }
    for (unsigned cart = 0U; cart < simulation.state.cart_count; cart++)
        pending += simulation.state.carts[cart].rubble_sacks;
    return pending;
}

static void invariants(void) {
    const building_clock_simulation_state_t* state = &simulation.state;
    CHECK(building_clock_scene_capture(&world, &simulation, &scene) == BUILDING_CLOCK_SCENE_OK);
    unsigned jobs = 0, loads = 0, debris = 0, temporary = 0;
    for (unsigned j = 0; j < BUILDING_CLOCK_MAX_JOBS; j++) {
        const building_clock_job_t* job = &state->jobs[j];
        jobs += job->status != BUILDING_CLOCK_JOB_UNUSED;
        if (live(job) && job->reserved_worker_id != BUILDING_CLOCK_INVALID_ID) {
            CHECK(job->reserved_worker_id < state->worker_count);
            CHECK(state->workers[job->reserved_worker_id].current_job_id == j);
        }
    }
    for (unsigned w = 0; w < state->worker_count; w++) {
        const building_clock_worker_t* worker = &state->workers[w];
        if (worker->current_job_id != BUILDING_CLOCK_INVALID_ID) {
            CHECK(worker->current_job_id < BUILDING_CLOCK_MAX_JOBS);
            CHECK(live(&state->jobs[worker->current_job_id]) || (state->jobs[worker->current_job_id].status == BUILDING_CLOCK_JOB_CANCELLED && worker->recovery_recalled));
            CHECK(state->jobs[worker->current_job_id].reserved_worker_id == w);
        }
        if (worker->reserved_edge_id != BUILDING_CLOCK_INVALID_EDGE_ID) {
            CHECK(worker->reserved_edge_id < world.navigation.edge_count);
            CHECK((simulation.navigation.edge_owner_masks[worker->reserved_edge_id] & (1U << w)) != 0U);
        }
    }
    for (unsigned edge = 0; edge < world.navigation.edge_count; edge++) {
        const uint16_t owners = simulation.navigation.edge_owner_masks[edge];
        CHECK((owners >> state->worker_count) == 0U);
        for (unsigned worker = 0; worker < state->worker_count; worker++)
            if ((owners & (1U << worker)) != 0U)
                CHECK(state->workers[worker].reserved_edge_id == edge);
    }
    for (unsigned node = 0; node < world.navigation.node_count; node++) {
        const uint16_t owners = simulation.navigation.node_owner_masks[node];
        CHECK((owners >> state->worker_count) == 0U);
        for (unsigned worker = 0; worker < state->worker_count; worker++)
            if ((owners & (1U << worker)) != 0U) {
                const building_clock_worker_t* w = &state->workers[worker];
                CHECK(w->presence == BUILDING_CLOCK_WORKER_PRESENT || w->presence == BUILDING_CLOCK_WORKER_ENTERING);
                CHECK(w->current_node_id == node || w->reserved_destination_node_id == node);
            }
    }
    for (unsigned id = 0; id < BUILDING_CLOCK_MAX_LOADS; id++) {
        const building_clock_load_t* load = &state->loads[id];
        loads += load->status != BUILDING_CLOCK_LOAD_UNUSED;
        if (load->status == BUILDING_CLOCK_LOAD_CARRIED) {
            CHECK(load->carrier_worker_id < state->worker_count);
            const uint8_t first = state->workers[load->carrier_worker_id].carried_load_id;
            CHECK(first < BUILDING_CLOCK_MAX_LOADS && (first == id || state->loads[first].companion_load_id == id));
        }
        if (load->status == BUILDING_CLOCK_LOAD_SUSPENDED) {
            CHECK(load->machinery_kind == BUILDING_CLOCK_MACHINERY_CRANE && load->machinery_id < state->crane_count);
            const uint8_t first = state->cranes[load->machinery_id].suspended_load_id;
            CHECK(first < BUILDING_CLOCK_MAX_LOADS && (first == id || state->loads[first].companion_load_id == id));
        }
    }
    for (unsigned id = 0; id < BUILDING_CLOCK_MAX_DEBRIS_PIECES; id++)
        debris += state->debris[id].status != BUILDING_CLOCK_DEBRIS_UNUSED;
    for (unsigned id = 0; id < BUILDING_CLOCK_MAX_TEMP_STRUCTURES; id++)
        temporary += state->temp_structures[id].status != BUILDING_CLOCK_TEMP_STRUCTURE_UNUSED;
    if (temporary > observed.temporary)
        observed.temporary = temporary;
    for (unsigned bay = 0; bay < world.debris_bay_count; bay++)
        if (state->recovery_sacks[bay] > observed.sacks)
            observed.sacks = state->recovery_sacks[bay];
    for (unsigned crane = 0; crane < state->crane_count; crane++) {
        const building_clock_crane_t* c = &state->cranes[crane];
        if (c->returned_kits > observed.returned_kits)
            observed.returned_kits = c->returned_kits;
        if (c->status == BUILDING_CLOCK_CRANE_IDLE || c->status == BUILDING_CLOCK_CRANE_RETURNING) {
            CHECK(c->suspended_load_id == BUILDING_CLOCK_INVALID_ID && c->operator_job_id == BUILDING_CLOCK_INVALID_ID && c->operator_worker_id == BUILDING_CLOCK_INVALID_ID);
        } else {
            CHECK(c->operator_worker_id < state->worker_count && c->operator_job_id < BUILDING_CLOCK_MAX_JOBS);
            CHECK(state->workers[c->operator_worker_id].current_job_id == c->operator_job_id);
            CHECK(state->jobs[c->operator_job_id].kind == BUILDING_CLOCK_JOB_OPERATE_CRANE);
        }
    }
    CHECK(jobs == state->used_job_slot_count && loads == state->used_load_slot_count);
    CHECK(debris == state->used_debris_slot_count && temporary == state->used_temp_structure_slot_count);
    CHECK((uint64_t)simulation.metrics.debris_created == (uint64_t)debris + pending_recovery() + simulation.metrics.rubble_sacks_recovered);
    CHECK(state->depot_inventory[0].quantity[BUILDING_CLOCK_MATERIAL_LOOSE_MASONRY] == simulation.metrics.rubble_sacks_recovered);
    for (unsigned d = 0; d < 4; d++)
        for (unsigned section = 0; section < state->digits[d].incoming.section_count; section++) {
            const uint8_t job = state->digits[d].incoming.sections[section].assigned_job_id;
            CHECK(job == BUILDING_CLOCK_INVALID_ID || (job < BUILDING_CLOCK_MAX_JOBS && live(&state->jobs[job])));
        }
    for (unsigned d = 0U; d < 4U; d++)
        if (state->digits[d].lifecycle >= BUILDING_CLOCK_DIGIT_FOUNDATION && state->digits[d].lifecycle <= BUILDING_CLOCK_DIGIT_COMPLETE)
            CHECK(state->digits[d].permanent_rope_access_checked);
    CHECK(simulation.metrics.evacuation_failures == 0U);
}

static void advance(bool compare) {
    const unsigned delta = profile_quanta ? 50U : 1000U;
    for (unsigned ms = 0U; ms < 1000U; ms += delta) {
        const clock_t before = clock();
        const building_clock_simulation_step_result_t result = building_clock_simulation_step(&simulation, &world, delta);
        const clock_t ticks = clock() - before;
        CHECK(result.status == BUILDING_CLOCK_SIMULATION_OK && result.processed_ms == delta && result.unconsumed_ms == 0U);
        observed.calls++;
        observed.ticks += (uint64_t)ticks;
        if (ticks > observed.peak) {
            observed.peak = ticks;
            observed.peak_ms = simulation.state.elapsed_ms;
        }
        const uint64_t bucket = (uint64_t)ticks * UINT64_C(1000000) / CLOCKS_PER_SEC / 5U;
        observed.histogram[bucket < 128U ? bucket : 127U]++;
    }
    if (compare) {
        /* No cloning after startup. Profiling also checks 20x50 ms against
         * 1x1000 ms chunking of the same elapsed time. */
        CHECK(building_clock_simulation_step(&replay, &world, 1000U).status == BUILDING_CLOCK_SIMULATION_OK);
        CHECK(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
    }
    invariants();
}

static void run(unsigned minutes, unsigned index, bool compare) {
    static const uint64_t seeds[] = {UINT64_C(0x2827ef2c6643fe98), UINT64_C(0x44b05394719c3d48), UINT64_C(0x6a09e667f3bcc909), UINT64_C(0x811f470770313572), UINT64_C(0xa678d9daf251c133)};
    root_seed = seeds[index];
    const building_clock_world_selection_result_t selected = building_clock_select_world(&world, root_seed, BUILDING_CLOCK_GENERATOR_VERSION);
    CHECK(selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED || selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    CHECK(world.topology_family == index);
    CHECK(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    CHECK(building_clock_simulation_set_time(&simulation, &world, 23U, 58U) == BUILDING_CLOCK_SIMULATION_OK);
    replay = simulation;
    memset(&observed, 0, sizeof(observed));
    uint64_t digit_started[4] = {0};
    unsigned single = 0U, single_stable = 0U, all_stable = 0U, unfinished = 0U;
    unsigned last_changed = 0U;
    bool interval_finished = false;
    unsigned first_finished_second = 0U;
    unsigned single_seconds[62] = {0};
    uint64_t active_samples = 0U, wait_samples = 0U, ambient_samples = 0U, workers_sampled = 0U;
    uint64_t stable_seconds = 0U;
    const clock_t started = clock();
    unsigned minute_of_day = 23U * 60U + 58U;
    printf("START world=%u seed=%016" PRIx64 " nodes=%u edges=%u minutes=%u replay=%u\n", index, root_seed, world.navigation.node_count, world.navigation.edge_count, minutes, compare);
    for (unsigned cart = 0U; cart < world.cart_route_count; cart++) {
        const building_clock_cart_route_t* route = &world.cart_routes[cart];
        printf("CART world=%u cart=%u from=%d,%d to=%d,%d\n", index, cart, route->stops[0].position.x, route->stops[0].position.y, route->stops[route->stop_count - 1U].position.x,
               route->stops[route->stop_count - 1U].position.y);
    }
    for (unsigned bay = 0U; bay < world.debris_bay_count; bay++) {
        const building_clock_debris_bay_t* b = &world.debris_bays[bay];
        printf("BAY world=%u bay=%u service=%d,%d\n", index, bay, b->area.x + b->area.width / 2, world.navigation.nodes[b->access_node_id].position.y);
    }
    for (unsigned second = 1U; second <= minutes * 60U; second++) {
        advance(compare);
        const bool stable = !building_clock_simulation_transition_active(&simulation);
        stable_seconds += stable;
        if (stable && !interval_finished)
            first_finished_second = (second - 1U) % 60U + 1U;
        interval_finished |= stable;
        for (unsigned d = 0; d < 4; d++) {
            CHECK(simulation.state.digits[d].lifecycle == BUILDING_CLOCK_DIGIT_STABLE || simulation.state.elapsed_ms - digit_started[d] <= 300000U);
        }
        for (unsigned w = 0; w < simulation.state.worker_count; w++) {
            const building_clock_worker_t* worker = &simulation.state.workers[w];
            if (worker->presence != BUILDING_CLOCK_WORKER_PRESENT)
                continue;
            workers_sampled++;
            const bool waiting = worker->state == BUILDING_CLOCK_WORKER_WAIT || worker->state == BUILDING_CLOCK_WORKER_YIELD_OR_TURN;
            wait_samples += waiting;
            if (worker->current_job_id != BUILDING_CLOCK_INVALID_ID || worker->platform_activity_phase == BUILDING_CLOCK_PLATFORM_CART_PUSH)
                active_samples += !waiting;
            else
                ambient_samples++;
        }
        if (second % 60U == 0U) {
            if (last_changed != 0U) {
                all_stable += interval_finished;
                unfinished += !interval_finished;
                if (last_changed == 1U) {
                    single++;
                    single_stable += interval_finished;
                    single_seconds[interval_finished ? first_finished_second : 61U]++;
                }
            }
            minute_of_day = (minute_of_day + 1U) % 1440U;
            const uint8_t digits[4] = {(uint8_t)(minute_of_day / 60U / 10U), (uint8_t)(minute_of_day / 60U % 10U), (uint8_t)(minute_of_day % 60U / 10U), (uint8_t)(minute_of_day % 10U)};
            last_changed = 0U;
            for (unsigned d = 0; d < 4; d++)
                if (simulation.state.digits[d].target_digit != digits[d]) {
                    digit_started[d] = simulation.state.elapsed_ms;
                    last_changed++;
                }
            CHECK(building_clock_simulation_set_time(&simulation, &world, (uint8_t)(minute_of_day / 60U), (uint8_t)(minute_of_day % 60U)) == BUILDING_CLOCK_SIMULATION_OK);
            for (unsigned d = 0U; d < 4U; d++)
                if (digit_started[d] == simulation.state.elapsed_ms)
                    CHECK(!simulation.state.digits[d].permanent_rope_access_checked && !simulation.state.digits[d].permanent_rope_access_ready);
            if (compare) {
                CHECK(building_clock_simulation_set_time(&replay, &world, (uint8_t)(minute_of_day / 60U), (uint8_t)(minute_of_day % 60U)) == BUILDING_CLOCK_SIMULATION_OK);
                CHECK(memcmp(&simulation, &replay, sizeof(simulation)) == 0);
            }
            interval_finished = false;
            first_finished_second = 0U;
        }
        if (second % 3600U == 0U)
            printf("HOUR world=%u hour=%u stable=%u single=%u/%u jobs=%u loads=%u debris=%u crane=%u animal=%u deaths=%u replacements=%u\n", index, second / 3600U, all_stable, single_stable, single,
                   simulation.state.used_job_slot_count, simulation.state.used_load_slot_count, simulation.state.used_debris_slot_count, simulation.metrics.crane_trips,
                   simulation.state.animals.sequences_completed, simulation.state.accident.deaths, simulation.state.accident.replacements);
    }
    const double cpu = (double)(clock() - started) / CLOCKS_PER_SEC;
    printf("RESULT world=%u single=%u/%u whole-clock-stable=%u unfinished-inputs=%u stable-seconds=%" PRIu64 " active=%.1f%% wait=%.1f%% ambient=%.1f%% cpu=%.3fs sim-hour-cpu=%.3fs\n", index,
           single_stable, single, all_stable, unfinished, stable_seconds, 100.0 * (double)active_samples / (double)workers_sampled, 100.0 * (double)wait_samples / (double)workers_sampled,
           100.0 * (double)ambient_samples / (double)workers_sampled, cpu, cpu * 60.0 / minutes);
    printf("COUNTERS world=%u completed-digits=%u jobs=%u cancelled=%u routes-failed=%u waits=%u capacity-delays=%u crane=%u delivered=%u recovered=%u chute=%u pending=%u created=%u animal=%u/%u "
           "accident=%u/%u/%u peak=%u/%u/%u/%u\n",
           index, simulation.metrics.digits_completed, simulation.metrics.jobs_completed, simulation.metrics.jobs_cancelled, simulation.metrics.route_failures, simulation.metrics.wait_events,
           simulation.metrics.transition_capacity_delays, simulation.metrics.crane_trips, simulation.metrics.crane_kits_delivered, simulation.metrics.rubble_sacks_recovered,
           simulation.metrics.chute_sacks_recovered, pending_recovery(), simulation.metrics.debris_created, simulation.state.animals.sequences_completed, simulation.state.animals.sequences_started,
           simulation.state.accident.deaths, simulation.state.accident.replacements, simulation.state.accident.aborted, simulation.metrics.peak_job_slots, simulation.metrics.peak_load_slots,
           simulation.metrics.peak_debris_pieces, simulation.metrics.peak_falling_sections);
    unsigned total = 0U, p50 = single == 0U ? 0U : 61U, p90 = p50;
    for (unsigned second = 1U; second < 62U; second++) {
        total += single_seconds[second];
        if (single != 0U && p50 == 61U && total * 2U >= single)
            p50 = second;
        if (single != 0U && p90 == 61U && total * 10U >= single * 9U)
            p90 = second;
    }
    uint64_t sampled = 0U;
    unsigned p95_bucket = 0U;
    for (unsigned bucket = 0U; bucket < 128U; bucket++) {
        sampled += observed.histogram[bucket];
        if (sampled * 100U >= observed.calls * 95U) {
            p95_bucket = bucket;
            break;
        }
    }
    printf("DISTRIBUTION world=%u single-p50=%us single-p90=%us (61=censored beyond minute); temp-peak=%u sacks-per-bay-peak=%u crane-stock-peak=%u\n", index, p50, p90, observed.temporary,
           observed.sacks, observed.returned_kits);
    printf("CPU world=%u call-delta=%ums calls=%" PRIu64 " mean=%.3fus p95=%s%uus max=%.3fus at=%" PRIu64 "ms; primary simulation only, host clock overhead included\n", index,
           profile_quanta ? 50U : 1000U, observed.calls, (double)observed.ticks * 1e6 / CLOCKS_PER_SEC / (double)observed.calls, p95_bucket == 127U ? ">=" : "<",
           p95_bucket == 127U ? 635U : (p95_bucket + 1U) * 5U, (double)observed.peak * 1e6 / CLOCKS_PER_SEC, observed.peak_ms);
    unsigned drain = 0U;
    while ((building_clock_simulation_transition_active(&simulation) || pending_recovery() > 0U || simulation.state.used_debris_slot_count > 0U) && drain < 600U) {
        advance(compare);
        drain++;
    }
    CHECK(!building_clock_simulation_transition_active(&simulation));
    CHECK(simulation.state.used_debris_slot_count == 0U && simulation.state.used_temp_structure_slot_count == 0U);
    for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++) {
        const building_clock_load_t* load = &simulation.state.loads[id];
        CHECK(load->status == BUILDING_CLOCK_LOAD_UNUSED || (load->status == BUILDING_CLOCK_LOAD_LANDED && load->digit_id == BUILDING_CLOCK_INVALID_ID &&
                                                             load->carrier_worker_id == BUILDING_CLOCK_INVALID_ID && load->machinery_kind == BUILDING_CLOCK_MACHINERY_NONE));
    }
    CHECK(pending_recovery() == 0U && simulation.metrics.rubble_sacks_recovered == simulation.metrics.debris_created);
    unsigned stored = 0U;
    for (unsigned bay = 0U; bay < world.debris_bay_count; bay++)
        stored += simulation.state.recovery_sacks[bay];
    printf("DRAIN world=%u seconds=%u active transports/debris/temp clear, stored kits=%u bay sacks=%u (diagnostic fixed-target drain, excluded from continuous measurements)\n", index, drain,
           simulation.state.used_load_slot_count, stored);
    printf("INCIDENTS world=%u head-hits=%u retaliation(started/completed/cancelled)=%u/%u/%u phase=%u (including drain)\n", index, simulation.state.balance_events.head_hits,
           simulation.state.retaliation.started, simulation.state.retaliation.completed, simulation.state.retaliation.cancelled, simulation.state.retaliation.phase);
}

int main(int argc, char** argv) {
    unsigned minutes = 1440U, first = 0U, last = 5U;
    bool compare = false;
    setvbuf(stdout, NULL, _IONBF, 0U);
    for (int arg = 1; arg < argc; arg++) {
        if (strcmp(argv[arg], "--minutes") == 0 && arg + 1 < argc)
            minutes = (unsigned)strtoul(argv[++arg], NULL, 0);
        else if (strcmp(argv[arg], "--world") == 0 && arg + 1 < argc) {
            first = (unsigned)strtoul(argv[++arg], NULL, 0);
            last = first + 1U;
        } else if (strcmp(argv[arg], "--replay") == 0)
            compare = true;
        else if (strcmp(argv[arg], "--profile-quanta") == 0)
            profile_quanta = true;
        else {
            fprintf(stderr, "Usage: %s [--world 0..4] [--minutes 1..10080] [--replay] [--profile-quanta]\n", argv[0]);
            return 2;
        }
    }
    if (minutes == 0U || minutes > 10080U || first >= 5U)
        return 2;
    for (unsigned world_id = first; world_id < last; world_id++)
        run(minutes, world_id, compare);
    printf("SIZES world=%zu simulation=%zu state=%zu snapshot=%zu worker=%zu; host diagnostics only, no allocations in simulation\n", sizeof(world), sizeof(simulation), sizeof(simulation.state),
           sizeof(scene), sizeof(building_clock_worker_t));
    return 0;
}
