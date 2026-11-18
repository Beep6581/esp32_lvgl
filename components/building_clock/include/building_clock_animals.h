#pragma once

#include "building_clock_simulation.h"

/* Independent incidental story. No worker/job/material/reservation mutations.
 * Trigger returns false if busy or no free-handed worker has suitable access.
 * Cancel/reset is explicit; ordinary minute changes do not interrupt animals. */
void building_clock_animals_init(building_clock_simulation_t* simulation, const building_clock_world_t* world);
bool building_clock_animals_trigger(building_clock_simulation_t* simulation, const building_clock_world_t* world);
void building_clock_animals_cancel(building_clock_simulation_t* simulation);
void building_clock_animals_step(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t elapsed_ms);
/* Semantic displacement from the real route contact point during an evasive leap. */
building_clock_point_t building_clock_animal_jump_offset(const building_clock_animal_t* animal);
