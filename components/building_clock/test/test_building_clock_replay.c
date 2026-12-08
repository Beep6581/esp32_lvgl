#include "building_clock_clock.h"
#include "building_clock_generator.h"
#include "building_clock_replay.h"
#include "building_clock_world_selection.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef NDEBUG
#error "Replay tests require assertions"
#endif

int main(void) {
    static building_clock_world_t world, saved_world;
    static building_clock_simulation_t simulation, saved;
    const building_clock_world_selection_result_t result = building_clock_select_world(&world, UINT64_C(0x8035eeb5f01fec26), BUILDING_CLOCK_GENERATOR_VERSION);
    assert(result.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED);
    /* Fixed compiler-independent reference: formerly GCC and Clang gave this
     * bridge different endpoints due to two random draws in one argument list. */
    assert(world.platforms[4].x_start == 185 && world.platforms[4].x_end == 301);
    assert(building_clock_replay_world_hash(&world) == UINT32_C(0xa855c19d));
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    building_clock_clock_t wall = {0};
    const building_clock_local_time_t start = {.date = {.year = 1984, .month = 10, .day = 26}, .hour = 14, .minute = 37};
    int64_t epoch;
    assert(building_clock_epoch_ms(&start, 0, &epoch));
    assert(building_clock_clock_sync(&wall, &simulation, &world, epoch, 0) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_replay_state_hash(&simulation) == UINT32_C(0x128bf7da));
    for (unsigned tick = 0U; tick < 100U; tick++)
        assert(building_clock_clock_step(&wall, &simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_replay_state_hash(&simulation) == UINT32_C(0xdd7b1e58));
    saved = simulation;
    saved_world = world;
    const uint32_t hash = building_clock_replay_state_hash(&simulation);
    (void)building_clock_replay_world_hash(&world);
    assert(memcmp(&simulation, &saved, sizeof(saved)) == 0 && memcmp(&world, &saved_world, sizeof(world)) == 0);
    simulation.state.workers[0].position.x++;
    assert(building_clock_replay_state_hash(&simulation) != hash);
    puts("Fixed world/initial/5-second replay vectors and read-only semantic fingerprints passed");
    return 0;
}
