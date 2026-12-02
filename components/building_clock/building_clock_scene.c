#include "building_clock_scene.h"

#include <stddef.h>
#include <string.h>

static bool world_counts_are_valid(const building_clock_world_t* world) {
    return world->platform_count <= BUILDING_CLOCK_MAX_PLATFORM_SPANS && world->ladder_count <= BUILDING_CLOCK_MAX_LADDERS && world->major_support_count <= BUILDING_CLOCK_MAX_MAJOR_SUPPORTS &&
           world->crane_count <= BUILDING_CLOCK_MAX_CRANES && world->lift_count <= BUILDING_CLOCK_MAX_LIFTS && world->cart_route_count <= BUILDING_CLOCK_MAX_CART_ROUTES &&
           world->depot_count <= BUILDING_CLOCK_MAX_MATERIAL_DEPOTS && world->debris_bay_count <= BUILDING_CLOCK_MAX_DEBRIS_BAYS && world->staging_area_count <= BUILDING_CLOCK_MAX_STAGING_AREAS &&
           world->worker_spawn_count <= BUILDING_CLOCK_MAX_WORKER_SPAWNS && world->temp_attachment_set_count <= BUILDING_CLOCK_MAX_TEMP_ATTACHMENT_SETS &&
           world->navigation.node_count <= BUILDING_CLOCK_MAX_NAV_NODES && world->navigation.edge_count <= BUILDING_CLOCK_MAX_NAV_EDGES;
}

static bool state_counts_are_valid(const building_clock_world_t* world, const building_clock_simulation_state_t* state) {
    const building_clock_preparation_t* preparation = &state->preparation;
    if (state->worker_count > BUILDING_CLOCK_MAX_WORKERS || preparation->hour > 23U || preparation->minute > 59U || preparation->prepared_mask > 15U || preparation->evacuating_mask > 15U ||
        (preparation->added_hazard_mask & preparation->evacuating_mask) != preparation->added_hazard_mask || (preparation->positioned_worker_mask >> state->worker_count) != 0U) {
        return false;
    }
    const building_clock_accident_t* accident = &state->accident;
    if (accident->phase > BUILDING_CLOCK_ACCIDENT_AFTERMATH ||
        (accident->phase != BUILDING_CLOCK_ACCIDENT_IDLE &&
         (accident->worker_id >= state->worker_count || (accident->entry_node_id != BUILDING_CLOCK_INVALID_ID && accident->entry_node_id >= world->navigation.node_count))) ||
        (accident->phase == BUILDING_CLOCK_ACCIDENT_AFTERMATH && accident->elapsed_ms < accident->impact_ms))
        return false;
    if (state->next_site_event >= BUILDING_CLOCK_RECENT_SITE_EVENTS || state->worker_count > BUILDING_CLOCK_MAX_WORKERS || state->used_job_slot_count > BUILDING_CLOCK_MAX_JOBS ||
        state->used_temp_structure_slot_count > BUILDING_CLOCK_MAX_TEMP_STRUCTURES || state->used_load_slot_count > BUILDING_CLOCK_MAX_LOADS ||
        state->used_debris_slot_count > BUILDING_CLOCK_MAX_DEBRIS_PIECES || state->falling_section_count > BUILDING_CLOCK_MAX_FALLING_SECTIONS || state->cart_count > BUILDING_CLOCK_MAX_CARTS ||
        state->crane_count > BUILDING_CLOCK_MAX_CRANES || state->lift_count > BUILDING_CLOCK_MAX_LIFTS || state->hazard_count > BUILDING_CLOCK_MAX_HAZARDS) {
        return false;
    }
    for (uint8_t digit = 0U; digit < BUILDING_CLOCK_DIGIT_COUNT; digit++) {
        if (state->digits[digit].outgoing.section_count > BUILDING_CLOCK_MAX_DIGIT_SECTIONS || state->digits[digit].incoming.section_count > BUILDING_CLOCK_MAX_DIGIT_SECTIONS) {
            return false;
        }
    }
    for (uint8_t bay = 0U; bay < world->debris_bay_count; bay++) {
        const building_clock_recovery_chute_t* chute = &state->recovery_chutes[bay];
        if (chute->elapsed_ms > BUILDING_CLOCK_RECOVERY_CHUTE_MS || chute->waiting_ms > BUILDING_CLOCK_RECOVERY_TROLLEY_GRACE_MS || (!chute->carrying_sack && chute->elapsed_ms != 0U)) {
            return false;
        }
    }
    for (uint8_t worker = 0U; worker < state->worker_count; worker++) {
        const building_clock_worker_t* w = &state->workers[worker];
        if (w->presence > BUILDING_CLOCK_WORKER_ENTERING ||
            (w->presence != BUILDING_CLOCK_WORKER_PRESENT && (w->current_job_id != BUILDING_CLOCK_INVALID_ID || w->carried_load_id != BUILDING_CLOCK_INVALID_ID ||
                                                              w->carried_debris_id != BUILDING_CLOCK_INVALID_ID || w->reserved_edge_id != BUILDING_CLOCK_INVALID_EDGE_ID)))
            return false;
        if (w->site_activity > BUILDING_CLOCK_UPKEEP_SURVEY ||
            (w->site_activity != BUILDING_CLOCK_UPKEEP_NONE && (w->site_station_id >= world->platform_count || w->site_phase > BUILDING_CLOCK_UPKEEP_PUT_DOWN ||
                                                                (w->site_partner_id != BUILDING_CLOCK_INVALID_ID && w->site_partner_id >= state->worker_count)))) {
            return false;
        }
    }
    for (uint8_t station = 0U; station < world->platform_count; station++) {
        const building_clock_upkeep_station_t* s = &state->upkeep[station];
        if (s->enabled && s->owner_worker_id != BUILDING_CLOCK_INVALID_ID &&
            (s->owner_worker_id >= state->worker_count || state->workers[s->owner_worker_id].site_station_id != station ||
             state->workers[s->owner_worker_id].site_activity == BUILDING_CLOCK_UPKEEP_NONE)) {
            return false;
        }
    }
    return true;
}

static bool worker_can_use_presentation_spacing(const building_clock_world_t* world, const building_clock_worker_t* worker) {
    if (worker->presence != BUILDING_CLOCK_WORKER_PRESENT || worker->state == BUILDING_CLOCK_WORKER_CLIMB || worker->rope.phase != BUILDING_CLOCK_ROPE_NONE ||
        worker->platform_activity_phase != BUILDING_CLOCK_PLATFORM_NONE) {
        return false;
    }
    if (worker->reserved_edge_id < world->navigation.edge_count) {
        const building_clock_nav_edge_t* edge = &world->navigation.edges[worker->reserved_edge_id];
        return edge->kind == BUILDING_CLOCK_NAV_EDGE_WALK && edge->capacity > 1U;
    }
    return worker->current_node_id < world->navigation.node_count && building_clock_navigation_node_capacity(world, worker->current_node_id) > 1U;
}

static void set_worker_presentation_positions(building_clock_scene_snapshot_t* snapshot) {
    const building_clock_world_t* world = snapshot->world;
    for (uint8_t worker_id = 0U; worker_id < snapshot->state.worker_count; worker_id++) {
        const building_clock_worker_t* worker = &snapshot->state.workers[worker_id];
        building_clock_point_t* position = &snapshot->worker_presentation_positions[worker_id];
        *position = worker->position;
        position->y = (int16_t)(position->y + worker->passing_side * 3);
        if (!worker_can_use_presentation_spacing(world, worker)) {
            continue;
        }

        uint8_t group_count = 0U;
        uint8_t rank = 0U;
        for (uint8_t other_id = 0U; other_id < snapshot->state.worker_count; other_id++) {
            const building_clock_worker_t* other = &snapshot->state.workers[other_id];
            if (other->position.x == worker->position.x && other->position.y == worker->position.y && worker_can_use_presentation_spacing(world, other)) {
                if (other_id < worker_id) {
                    rank++;
                }
                group_count++;
            }
        }
        if (group_count > 1U) {
            const int16_t offset = (int16_t)(((int16_t)(2U * rank) - (int16_t)group_count + 1) * 3);
            position->x = (int16_t)(position->x + offset);
            if (position->x < 4) {
                position->x = 4;
            } else if (position->x >= BUILDING_CLOCK_WORLD_WIDTH - 4) {
                position->x = BUILDING_CLOCK_WORLD_WIDTH - 5;
            }
        }
    }
}

building_clock_scene_status_t building_clock_scene_capture(const building_clock_world_t* world, const building_clock_simulation_t* simulation, building_clock_scene_snapshot_t* snapshot) {
    if (world == NULL || simulation == NULL || snapshot == NULL) {
        return BUILDING_CLOCK_SCENE_INVALID_ARGUMENT;
    }
    if (!world_counts_are_valid(world)) {
        memset(snapshot, 0, sizeof(*snapshot));
        return BUILDING_CLOCK_SCENE_INVALID_WORLD;
    }
    if (!state_counts_are_valid(world, &simulation->state)) {
        memset(snapshot, 0, sizeof(*snapshot));
        return BUILDING_CLOCK_SCENE_INVALID_STATE;
    }

    *snapshot = (building_clock_scene_snapshot_t){
        .world = world,
        .state = simulation->state,
        .navigation = simulation->navigation,
        .metrics = simulation->metrics,
    };
    set_worker_presentation_positions(snapshot);
    return BUILDING_CLOCK_SCENE_OK;
}

const char* building_clock_scene_status_name(building_clock_scene_status_t status) {
    switch (status) {
    case BUILDING_CLOCK_SCENE_OK:
        return "ok";
    case BUILDING_CLOCK_SCENE_INVALID_ARGUMENT:
        return "invalid argument";
    case BUILDING_CLOCK_SCENE_INVALID_WORLD:
        return "invalid world";
    case BUILDING_CLOCK_SCENE_INVALID_STATE:
        return "invalid simulation state";
    default:
        return "unknown";
    }
}
