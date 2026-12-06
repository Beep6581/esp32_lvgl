/* Host-only linker-wrap diagnostic. Calls the real route finder and the same
 * clock/simulation code; does not instrument or alter firmware routing. */
#include "building_clock_clock.h"
#include "building_clock_generator.h"
#include "building_clock_world_selection.h"

#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static uint32_t queries;
static uint64_t examined_edges;
static uint64_t settled_nodes;
static building_clock_route_request_t seen_requests[512];
static uint16_t seen_masks[512];
static uint16_t unique_queries;

building_clock_route_status_t __real_building_clock_find_route(const building_clock_world_t* world, const building_clock_navigation_runtime_t* runtime, const building_clock_route_request_t* request,
                                                               building_clock_route_t* route);

building_clock_route_status_t __wrap_building_clock_find_route(const building_clock_world_t* world, const building_clock_navigation_runtime_t* runtime, const building_clock_route_request_t* request,
                                                               building_clock_route_t* route) {
    const building_clock_route_status_t status = __real_building_clock_find_route(world, runtime, request, route);
    queries++;
    uint16_t seen = 0;
    while (seen < unique_queries) {
        const building_clock_route_request_t* prior = &seen_requests[seen];
        if (prior->start_node_id == request->start_node_id && prior->destination_node_id == request->destination_node_id &&
            prior->allow_temporary_connections == request->allow_temporary_connections && prior->carries_large_load == request->carries_large_load &&
            prior->allow_machinery_edges == request->allow_machinery_edges && seen_masks[seen] == runtime->active_temp_attachment_mask) {
            break;
        }
        seen++;
    }
    if (seen == unique_queries) {
        assert(unique_queries < 512);
        seen_requests[unique_queries] = *request;
        seen_masks[unique_queries++] = runtime->active_temp_attachment_mask;
    }
    if (route != NULL) {
        examined_edges += route->examined_edge_count;
        settled_nodes += route->settled_node_count;
    }
    return status;
}

int main(int argc, char** argv) {
    const uint64_t seed = argc > 1 ? strtoull(argv[1], NULL, 0) : UINT64_C(0x6a09e667f3bcc909);
    static building_clock_world_t world;
    static building_clock_simulation_t simulation;
    building_clock_clock_t clock_state = {0};
    const building_clock_world_selection_result_t selection = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(selection.status <= BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    const building_clock_local_time_t start = {.date = {.year = 1984, .month = 10, .day = 26}, .hour = 14, .minute = 37, .second = 35};
    int64_t epoch;
    assert(building_clock_epoch_ms(&start, 0, &epoch));
    assert(building_clock_clock_sync(&clock_state, &simulation, &world, epoch, 0) == BUILDING_CLOCK_SIMULATION_OK);
    uint64_t next_recycle_ms = 1000;
    uint32_t maximum_queries = 0;
    uint64_t peak_time = 0, maximum_edges = 0, total_queries = 0, total_unique = 0, total_edges = 0;
    clock_t maximum_cpu = 0;
    puts("ms,queries,examined_edges,settled_nodes,unique_queries,target,phases,jobs,loads,staged,placed");
    while (simulation.state.elapsed_ms < 100000) {
        queries = 0;
        examined_edges = 0;
        settled_nodes = 0;
        unique_queries = 0;
        const clock_t before = clock();
        assert(building_clock_clock_step(&clock_state, &simulation, &world, 50).processed_ms == 50);
        const clock_t cpu = clock() - before;
        if (cpu > maximum_cpu)
            maximum_cpu = cpu;
        total_queries += queries;
        total_unique += unique_queries;
        total_edges += examined_edges;
        if (queries > maximum_queries) {
            maximum_queries = queries;
            maximum_edges = examined_edges;
            peak_time = simulation.state.elapsed_ms;
        }
        if (queries >= 10) {
            const building_clock_simulation_state_t* state = &simulation.state;
            printf("%" PRIu64 ",%" PRIu32 ",%" PRIu64 ",%" PRIu64 ",%u,%02u:%02u,%u/%u/%u/%u,%u,%u,%" PRIu32 ",%" PRIu32 "\n", state->elapsed_ms, queries, examined_edges, settled_nodes,
                   unique_queries, state->target_hour, state->target_minute, state->digits[0].lifecycle, state->digits[1].lifecycle, state->digits[2].lifecycle, state->digits[3].lifecycle,
                   state->used_job_slot_count, state->used_load_slot_count, simulation.metrics.sections_staged, simulation.metrics.sections_placed);
        }
        if (simulation.state.elapsed_ms >= next_recycle_ms) {
            if (!building_clock_simulation_transition_active(&simulation)) {
                for (uint8_t id = 0; id < BUILDING_CLOCK_MAX_JOBS; id++) {
                    const building_clock_job_status_t status = simulation.state.jobs[id].status;
                    if (status == BUILDING_CLOCK_JOB_COMPLETE || status == BUILDING_CLOCK_JOB_CANCELLED)
                        (void)building_clock_simulation_recycle_job(&simulation, id);
                }
            }
            next_recycle_ms = simulation.state.elapsed_ms + 1000;
        }
    }
    fprintf(stderr, "seed=%016" PRIx64 " peak queries=%" PRIu32 " at ms=%" PRIu64 " examined=%" PRIu64 "\n", seed, maximum_queries, peak_time, maximum_edges);
    fprintf(stderr, "total queries=%" PRIu64 " unique-per-quantum=%" PRIu64 " examined=%" PRIu64 " peak host quantum CPU=%.3fms (includes diagnostic overhead)\n", total_queries, total_unique,
            total_edges, (double)maximum_cpu * 1000 / CLOCKS_PER_SEC);
    return 0;
}
