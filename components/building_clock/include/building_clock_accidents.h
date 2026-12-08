#pragma once

#include "building_clock_simulation.h"

#define BUILDING_CLOCK_ACCIDENT_PARTICLES 16U
#define BUILDING_CLOCK_ACCIDENT_BODY_HEIGHT 18U
#define BUILDING_CLOCK_ACCIDENT_STUMBLE_MS 450U
#define BUILDING_CLOCK_ACCIDENT_ENTRY_MS 650U
#define BUILDING_CLOCK_RETALIATION_ANGER_MS 700U
#define BUILDING_CLOCK_RETALIATION_STRIKE_MS 240U
#define BUILDING_CLOCK_RETALIATION_FALL_MS 800U
#define BUILDING_CLOCK_RETALIATION_TIMEOUT_MS 120000U

typedef enum {
    BUILDING_CLOCK_AFTERLIFE_AUTO = 0,
    BUILDING_CLOCK_AFTERLIFE_HEAVEN,
    BUILDING_CLOCK_AFTERLIFE_HELL,
} building_clock_afterlife_t;

void building_clock_accidents_init(building_clock_simulation_t* simulation, const building_clock_world_t* world);
/* Reschedules automatic starts with +/-20% variation. Zero disables them;
 * intervals above one day are rejected. Explicit test triggers still work. */
bool building_clock_accidents_set_interval(building_clock_simulation_t* simulation, uint32_t mean_ms);
/* Refuses busy workers and unsafe local columns; never kills an
 * equipment operator or abandons construction cargo. False leaves state intact. */
bool building_clock_accidents_trigger(building_clock_simulation_t* simulation, const building_clock_world_t* world, building_clock_afterlife_t fate);
/* Policy changes reschedule spontaneous balance opportunities. Explicit balance
 * triggers and physical bottle hits remain independent of that interval. */
bool building_clock_incidents_set_policy(building_clock_simulation_t* simulation, const building_clock_incident_policy_t* policy);
bool building_clock_balance_trigger(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id, building_clock_balance_cause_t cause);
void building_clock_balance_step(building_clock_simulation_t* simulation, const building_clock_world_t* world);
void building_clock_retaliation_step(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t elapsed_ms);
/* Includes safe disengagement/recovery; roster incarnation prevents slot reuse. */
bool building_clock_retaliation_claims_worker(const building_clock_simulation_t* simulation, uint8_t worker_id);
void building_clock_bottles_step(building_clock_simulation_t* simulation, const building_clock_world_t* world, const building_clock_point_t previous_positions[BUILDING_CLOCK_MAX_WORKERS],
                                 uint16_t previous_present_mask, uint32_t elapsed_ms);
void building_clock_accidents_step(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t elapsed_ms);
/* Pure integer presentation geometry in world units; no renderer state. */
building_clock_point_t building_clock_accident_fall_position(const building_clock_accident_t* accident, uint32_t elapsed_ms);
bool building_clock_accident_particle(const building_clock_accident_t* accident, unsigned index, uint32_t impact_age_ms, building_clock_point_t* position);
bool building_clock_accident_departure(const building_clock_accident_t* accident, uint32_t impact_age_ms, building_clock_point_t* position);
