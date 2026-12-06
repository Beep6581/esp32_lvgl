#pragma once

#include "building_clock_simulation.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BUILDING_CLOCK_SCENE_OK = 0,
    BUILDING_CLOCK_SCENE_INVALID_ARGUMENT,
    BUILDING_CLOCK_SCENE_INVALID_WORLD,
    BUILDING_CLOCK_SCENE_INVALID_STATE,
} building_clock_scene_status_t;

/*
 * The immutable world remains owned by the caller. Mutable semantic state is
 * copied so a renderer can inspect one coherent scene without owning or
 * changing simulation data.
 */
typedef struct {
    const building_clock_world_t* world;
    building_clock_simulation_state_t state;
    building_clock_navigation_runtime_t navigation;
    building_clock_simulation_metrics_t metrics;
    /* Stable design-space spacing for workers sharing a broad semantic area. */
    building_clock_point_t worker_presentation_positions[BUILDING_CLOCK_MAX_WORKERS];
} building_clock_scene_snapshot_t;

building_clock_scene_status_t building_clock_scene_capture(const building_clock_world_t* world, const building_clock_simulation_t* simulation, building_clock_scene_snapshot_t* snapshot);
/* Read-only presentation between consecutive 50 ms samples. Discrete ownership,
 * identities and phases change only at sample boundaries. Integer positions and
 * continuous animation clocks interpolate; neither simulation is advanced.
 * output must be distinct from both inputs. Out-of-range times are clamped. */
void building_clock_scene_interpolate(const building_clock_scene_snapshot_t* previous, const building_clock_scene_snapshot_t* current, uint64_t elapsed_ms, building_clock_scene_snapshot_t* output);
const char* building_clock_scene_status_name(building_clock_scene_status_t status);

#ifdef __cplusplus
}
#endif
