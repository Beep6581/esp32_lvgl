#pragma once

#include "building_clock_simulation.h"

/* Screen-wide mean opportunities, not per-worker lotteries. Busy/unsafe events
 * remain due; successful admissions schedule a fresh independently jittered gap. */
typedef struct {
    uint32_t interval_ms[BUILDING_CLOCK_EVENT_COUNT];
    uint32_t fatal_interval_ms, animal_interval_ms;
    uint16_t jitter_per_mille;
    uint16_t work_ms, meeting_ms, pickup_ms;
    building_clock_incident_policy_t incidents;
} building_clock_event_tuning_t;

extern const building_clock_event_tuning_t building_clock_event_defaults;

uint32_t building_clock_event_delay(building_clock_random_t* random, uint32_t mean_ms);
bool building_clock_incidental_path_safe(const building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id, building_clock_point_t from, building_clock_point_t to);
/* Actual local hazards only; incidents need not reserve an entire work-front column. */
bool building_clock_incident_path_safe(const building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id, building_clock_point_t from, building_clock_point_t to);
bool building_clock_ambient_advance(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_id, uint32_t elapsed_ms);
void building_clock_incidental_finish(building_clock_simulation_t* simulation, uint8_t worker_id, bool completed);
