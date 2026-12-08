#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "building_clock_model.h"
#include "building_clock_random.h"
#include "building_clock_runtime_navigation.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BUILDING_CLOCK_SIMULATION_MAX_STEP_MS 1000U
#define BUILDING_CLOCK_SIMULATION_QUANTUM_MS 50U
#define BUILDING_CLOCK_CART_TRANSFER_MS 900U
#define BUILDING_CLOCK_RECOVERY_CHUTE_MS 1200U
#define BUILDING_CLOCK_RECOVERY_TROLLEY_GRACE_MS 60000U
#define BUILDING_CLOCK_WALK_MS_PER_UNIT 12U
#define BUILDING_CLOCK_BOTTLE_THROW_START_MS 1650U
#define BUILDING_CLOCK_BOTTLE_WINDUP_MS 75U
#define BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS 50U
#define BUILDING_CLOCK_BOTTLE_RELEASE_MS (BUILDING_CLOCK_BOTTLE_THROW_START_MS + BUILDING_CLOCK_BOTTLE_WINDUP_MS + BUILDING_CLOCK_BOTTLE_RELEASE_SWING_MS)
#define BUILDING_CLOCK_DRUNK_MS 8000U
#define BUILDING_CLOCK_DRUNK_WALK_FACTOR 3U
#define BUILDING_CLOCK_BOTTLE_FLIGHT_MS 1600U

typedef struct {
    uint32_t advance_preparation_ms;
    uint32_t advance_evacuation_check_ms;
    uint8_t advance_sections_per_digit;
    uint8_t advance_clearers;
    uint32_t preparation_ms;
    uint32_t minimum_evacuation_ms;
    uint32_t evacuation_margin_ms;
    uint32_t evacuation_contention_ms_per_worker;
    uint32_t section_failure_interval_ms;
    uint32_t falling_section_ms;
    uint32_t settling_ms;
    uint32_t changed_digit_stagger_ms;
    uint32_t clearing_minimum_ms;
    uint32_t foundation_minimum_ms;
    uint32_t structure_minimum_ms;
    uint32_t recognizable_minimum_ms;
    uint32_t finishing_minimum_ms;
    uint32_t debris_clear_action_ms;
    uint32_t section_place_action_ms;
    uint32_t section_secure_action_ms;
    uint32_t finishing_action_ms;
    uint32_t temporary_install_action_ms;
    uint32_t staging_action_ms;
    uint32_t crane_attach_action_ms;
    uint32_t relief_entry_interval_ms;
    uint32_t complete_hold_ms;
} building_clock_transition_pacing_t;

typedef enum {
    BUILDING_CLOCK_SIMULATION_OK = 0,
    BUILDING_CLOCK_SIMULATION_DELTA_CLAMPED,
    BUILDING_CLOCK_SIMULATION_INVALID_ARGUMENT,
    BUILDING_CLOCK_SIMULATION_INVALID_WORLD,
    BUILDING_CLOCK_SIMULATION_INVALID_STATE,
    BUILDING_CLOCK_SIMULATION_INVALID_TIME,
    BUILDING_CLOCK_SIMULATION_TRANSITION_ACTIVE,
    BUILDING_CLOCK_SIMULATION_CAPACITY_EXCEEDED,
    BUILDING_CLOCK_SIMULATION_UNSUPPORTED_JOB,
    BUILDING_CLOCK_SIMULATION_UNSAFE_TARGET,
} building_clock_simulation_status_t;

typedef struct {
    building_clock_job_kind_t kind;
    uint8_t priority;
    uint8_t target_node_id;
    uint16_t required_worker_capabilities;
    uint32_t action_duration_ms;
    uint64_t earliest_start_elapsed_ms;
    uint64_t desired_completion_elapsed_ms;
} building_clock_simple_job_spec_t;

typedef struct {
    uint32_t jobs_started;
    uint32_t jobs_completed;
    uint32_t jobs_cancelled;
    uint32_t jobs_recycled;
    uint32_t route_failures;
    uint32_t wait_events;
    uint32_t reservation_conflicts;
    uint32_t edge_reservations_acquired;
    uint32_t node_reservations_acquired;
    uint32_t clock_changes_started;
    uint32_t digits_changed;
    uint32_t workers_evacuated;
    uint32_t jobs_interrupted;
    uint32_t debris_created;
    uint32_t evacuation_failures;
    uint32_t transition_capacity_delays;
    uint32_t debris_cleared;
    uint32_t rubble_sacks_recovered;
    uint32_t chute_sacks_recovered;
    uint32_t trolley_loads_delivered;
    uint32_t sections_staged;
    uint32_t sections_placed;
    uint32_t sections_secured;
    uint32_t digits_completed;
    uint32_t maximum_evacuation_lead_ms;
    uint32_t relief_workers_entered;
    uint32_t paired_deliveries;
    uint32_t chained_rope_sections;
    uint32_t crane_trips;
    uint32_t crane_kits_delivered;
    uint32_t crane_kits_returned;
    uint32_t crane_aborts;
    uint32_t crane_estimated_saving_ms;
    uint8_t peak_active_workers;
    uint8_t peak_job_slots;
    uint8_t peak_load_slots;
    uint8_t peak_falling_sections;
    uint8_t peak_debris_pieces;
} building_clock_simulation_metrics_t;

typedef struct {
    uint32_t balance_interval_ms; /* Mean site opportunity interval, +/-20%; zero disables spontaneous starts. */
    uint16_t recovery_min_ms, recovery_max_ms;
    uint16_t edge_distance;
    uint16_t edge_fall_per_mille, bottle_edge_fall_per_mille;
    bool bottle_collisions;
    uint16_t retaliation_per_mille; /* Conditional head-hit opportunity; zero disables. */
} building_clock_incident_policy_t;

typedef enum {
    BUILDING_CLOCK_EVENT_BOTTLE = 0,
    BUILDING_CLOCK_EVENT_SMOKE,
    BUILDING_CLOCK_EVENT_REST,
    BUILDING_CLOCK_EVENT_TEA,
    BUILDING_CLOCK_EVENT_SWEEP,
    BUILDING_CLOCK_EVENT_TIGHTEN,
    BUILDING_CLOCK_EVENT_TOOLS,
    BUILDING_CLOCK_EVENT_PLAN,
    BUILDING_CLOCK_EVENT_TURN,
    BUILDING_CLOCK_EVENT_COUNT,
} building_clock_incidental_kind_t;

typedef struct {
    building_clock_simulation_state_t state;
    building_clock_navigation_runtime_t navigation;
    building_clock_random_t worker_random;
    building_clock_random_t transition_random;
    building_clock_random_t animal_random;
    building_clock_random_t accident_random;
    building_clock_transition_pacing_t pacing;
    building_clock_simulation_metrics_t metrics;
    /* Runtime admission ceiling. Set to initial worker_count for fixed-crew tests. */
    uint8_t crew_limit;
    /* A/B switch: prevents new crane dispatch; in-flight work still finishes. */
    bool crane_enabled;
    bool animals_enabled;          /* Automatic starts only; never changes worker resources. */
    uint32_t accident_interval_ms; /* Mean interval, +/-20%; zero disables automatic starts. */
    building_clock_incident_policy_t incident_policy;
    uint8_t accident_inspection_job_id;
    uint8_t accident_inspection_node_id;
    uint64_t incidental_due_ms[BUILDING_CLOCK_EVENT_COUNT];
    uint32_t incidental_started[BUILDING_CLOCK_EVENT_COUNT];
    uint32_t incidental_completed[BUILDING_CLOCK_EVENT_COUNT];
    uint32_t incidental_cancelled[BUILDING_CLOCK_EVENT_COUNT];
    uint64_t next_crew_entry_ms;
    uint64_t next_recovery_dispatch_ms;
} building_clock_simulation_t;

typedef struct {
    building_clock_simulation_status_t status;
    uint32_t requested_ms;
    uint32_t processed_ms;
    uint32_t unconsumed_ms;
} building_clock_simulation_step_result_t;

building_clock_simulation_status_t building_clock_simulation_init(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t worker_count);
/* Movement-time credit for a platform walk ending at end_ms. Absolute clock
 * division retains fractional thirds without extra per-worker state. */
uint32_t building_clock_worker_walk_elapsed(const building_clock_worker_t* worker, uint64_t end_ms, uint32_t elapsed_ms);
building_clock_simulation_status_t building_clock_simulation_add_job(building_clock_simulation_t* simulation, const building_clock_world_t* world, const building_clock_simple_job_spec_t* spec,
                                                                     uint8_t* job_id);
building_clock_simulation_status_t building_clock_simulation_cancel_job(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t job_id);
building_clock_simulation_status_t building_clock_simulation_recycle_job(building_clock_simulation_t* simulation, uint8_t job_id);
building_clock_simulation_status_t building_clock_simulation_set_time(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t hour, uint8_t minute);
building_clock_simulation_status_t building_clock_simulation_required_transition_lead(const building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t hour, uint8_t minute,
                                                                                      uint32_t* required_ms);
bool building_clock_simulation_transition_active(const building_clock_simulation_t* simulation);
/* Forecast does not change the displayed target or demolish existing masonry.
 * It commits through set_time at the monotonic boundary, even if unfinished. */
building_clock_simulation_status_t building_clock_simulation_forecast(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint8_t hour, uint8_t minute,
                                                                      uint64_t boundary_elapsed_ms);
void building_clock_simulation_cancel_forecast(building_clock_simulation_t* simulation, const building_clock_world_t* world);

/* The caller retains and later resubmits step_result.unconsumed_ms. */
building_clock_simulation_step_result_t building_clock_simulation_step(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t elapsed_ms);
const char* building_clock_simulation_status_name(building_clock_simulation_status_t status);

#ifdef __cplusplus
}
#endif
