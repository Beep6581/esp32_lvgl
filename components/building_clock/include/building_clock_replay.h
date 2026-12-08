#pragma once

#include "building_clock_simulation.h"

/* Read-only diagnostic fingerprints, not save files or full-state equality
 * proofs. Explicit integer fields avoid host/ESP padding and ABI differences.
 * Compare only at the same simulation quantum, after terminal-job recycling. */
uint32_t building_clock_replay_world_hash(const building_clock_world_t* world);
uint32_t building_clock_replay_state_hash(const building_clock_simulation_t* simulation);
