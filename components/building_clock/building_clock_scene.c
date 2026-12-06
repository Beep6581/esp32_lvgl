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

static uint32_t interpolate_clock(uint32_t from, uint32_t to, uint32_t offset) {
    return (uint32_t)((int64_t)from + ((int64_t)to - from) * offset / BUILDING_CLOCK_SIMULATION_QUANTUM_MS);
}

static building_clock_point_t interpolate_point(building_clock_point_t from, building_clock_point_t to, uint32_t offset) {
    return (building_clock_point_t){
        (int16_t)(from.x + ((int32_t)to.x - from.x) * (int32_t)offset / (int32_t)BUILDING_CLOCK_SIMULATION_QUANTUM_MS),
        (int16_t)(from.y + ((int32_t)to.y - from.y) * (int32_t)offset / (int32_t)BUILDING_CLOCK_SIMULATION_QUANTUM_MS),
    };
}

static void interpolate_animal(const building_clock_animal_t* from, const building_clock_animal_t* to, uint32_t offset, building_clock_animal_t* out) {
    if (from->visible != to->visible || from->pose != to->pose)
        return;
    out->position = interpolate_point(from->position, to->position, offset);
    out->pose_elapsed_ms = (uint16_t)interpolate_clock(from->pose_elapsed_ms, to->pose_elapsed_ms, offset);
    if (from->jump_duration_ms == to->jump_duration_ms && from->jump_elapsed_ms != 0U && to->jump_elapsed_ms != 0U)
        out->jump_elapsed_ms = (uint16_t)interpolate_clock(from->jump_elapsed_ms, to->jump_elapsed_ms, offset);
}

void building_clock_scene_interpolate(const building_clock_scene_snapshot_t* previous, const building_clock_scene_snapshot_t* current, uint64_t elapsed_ms, building_clock_scene_snapshot_t* output) {
    if (previous == NULL || current == NULL || output == NULL || output == previous || output == current)
        return;
    const uint64_t start = previous->state.elapsed_ms;
    const uint64_t end = current->state.elapsed_ms;
    if (previous->world == NULL || previous->world != current->world || end <= start || end - start != BUILDING_CLOCK_SIMULATION_QUANTUM_MS || elapsed_ms >= end) {
        *output = *current;
        return;
    }
    *output = *previous;
    if (elapsed_ms <= start)
        return;
    const uint32_t offset = (uint32_t)(elapsed_ms - start);
    building_clock_simulation_state_t* out = &output->state;
    const building_clock_simulation_state_t* from = &previous->state;
    const building_clock_simulation_state_t* to = &current->state;
    out->elapsed_ms = elapsed_ms;
    for (uint8_t id = 0; id < from->worker_count && id < to->worker_count; id++) {
        const building_clock_worker_t* a = &from->workers[id];
        const building_clock_worker_t* b = &to->workers[id];
        building_clock_worker_t* worker = &out->workers[id];
        if (a->presence != b->presence || a->incarnation != b->incarnation)
            continue;
        worker->position = interpolate_point(a->position, b->position, offset);
        if (a->rope.phase == b->rope.phase && a->rope.platform_id == b->rope.platform_id)
            worker->rope.anchor = interpolate_point(a->rope.anchor, b->rope.anchor, offset);
        output->worker_presentation_positions[id] = interpolate_point(previous->worker_presentation_positions[id], current->worker_presentation_positions[id], offset);
        if (a->state == b->state && a->current_job_id == b->current_job_id && a->reserved_edge_id == b->reserved_edge_id) {
            worker->state_elapsed_ms = interpolate_clock(a->state_elapsed_ms, b->state_elapsed_ms, offset);
            worker->edge_progress_per_mille = (uint16_t)interpolate_clock(a->edge_progress_per_mille, b->edge_progress_per_mille, offset);
        }
        if (a->site_activity == b->site_activity && a->site_phase == b->site_phase)
            worker->site_elapsed_ms = (uint16_t)interpolate_clock(a->site_elapsed_ms, b->site_elapsed_ms, offset);
        if (a->platform_activity_phase == b->platform_activity_phase)
            worker->behavior_timer_ms = interpolate_clock(a->behavior_timer_ms, b->behavior_timer_ms, offset);
    }
    for (uint8_t id = 0; id < BUILDING_CLOCK_MAX_LOADS; id++) {
        const building_clock_load_t* a = &from->loads[id];
        const building_clock_load_t* b = &to->loads[id];
        if (a->status == BUILDING_CLOCK_LOAD_UNUSED || a->status != b->status || a->digit_id != b->digit_id || a->section_id != b->section_id || a->carrier_worker_id != b->carrier_worker_id)
            continue;
        out->loads[id].position = interpolate_point(a->position, b->position, offset);
        out->loads[id].placement_progress_per_mille = (uint16_t)interpolate_clock(a->placement_progress_per_mille, b->placement_progress_per_mille, offset);
    }
    for (uint8_t id = 0; id < from->falling_section_count; id++) {
        building_clock_falling_section_t* section = &out->falling_sections[id];
        for (uint8_t next = 0; next < to->falling_section_count; next++) {
            const building_clock_falling_section_t* b = &to->falling_sections[next];
            if (section->source_digit_id == b->source_digit_id && section->source_section_id == b->source_section_id) {
                section->elapsed_ms = interpolate_clock(section->elapsed_ms, b->elapsed_ms, offset);
                break;
            }
        }
    }
    for (uint8_t id = 0; id < from->crane_count && id < to->crane_count; id++) {
        if (from->cranes[id].suspended_load_id == to->cranes[id].suspended_load_id)
            out->cranes[id].hook_position = interpolate_point(from->cranes[id].hook_position, to->cranes[id].hook_position, offset);
    }
    for (uint8_t id = 0; id < from->cart_count && id < to->cart_count; id++) {
        if (from->carts[id].status == to->carts[id].status && from->carts[id].current_stop_id == to->carts[id].current_stop_id) {
            out->carts[id].route_progress_per_mille = (uint16_t)interpolate_clock(from->carts[id].route_progress_per_mille, to->carts[id].route_progress_per_mille, offset);
            out->carts[id].transfer_elapsed_ms = (uint16_t)interpolate_clock(from->carts[id].transfer_elapsed_ms, to->carts[id].transfer_elapsed_ms, offset);
        }
    }
    for (uint8_t bay = 0; bay < previous->world->debris_bay_count; bay++) {
        if (from->recovery_chutes[bay].carrying_sack == to->recovery_chutes[bay].carrying_sack)
            out->recovery_chutes[bay].elapsed_ms = (uint16_t)interpolate_clock(from->recovery_chutes[bay].elapsed_ms, to->recovery_chutes[bay].elapsed_ms, offset);
    }
    if (from->animals.phase == to->animals.phase && from->animals.started_ms == to->animals.started_ms) {
        out->animals.phase_elapsed_ms = interpolate_clock(from->animals.phase_elapsed_ms, to->animals.phase_elapsed_ms, offset);
        interpolate_animal(&from->animals.mouse, &to->animals.mouse, offset, &out->animals.mouse);
        interpolate_animal(&from->animals.cat, &to->animals.cat, offset, &out->animals.cat);
    }
    if (from->accident.phase == to->accident.phase && from->accident.started == to->accident.started) {
        out->accident.elapsed_ms = interpolate_clock(from->accident.elapsed_ms, to->accident.elapsed_ms, offset);
        out->accident.entry_elapsed_ms = interpolate_clock(from->accident.entry_elapsed_ms, to->accident.entry_elapsed_ms, offset);
    }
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
