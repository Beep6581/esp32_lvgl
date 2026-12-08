#include "building_clock_replay.h"

static uint32_t word(uint32_t hash, uint32_t value) {
    for (unsigned byte = 0U; byte < 4U; byte++) {
        hash = (hash ^ (value & 255U)) * UINT32_C(16777619);
        value >>= 8U;
    }
    return hash;
}

static uint32_t wide(uint32_t hash, uint64_t value) {
    return word(word(hash, (uint32_t)value), (uint32_t)(value >> 32U));
}

static uint32_t point(uint32_t hash, building_clock_point_t p) {
    return word(word(hash, (uint16_t)p.x), (uint16_t)p.y);
}

uint32_t building_clock_replay_world_hash(const building_clock_world_t* world) {
    uint32_t hash = wide(UINT32_C(2166136261), world->replay.root_seed);
    hash = word(word(hash, world->replay.generator_version), world->replay.generation_attempt);
    hash = word(word(hash, world->platform_count), world->ladder_count);
    for (unsigned id = 0U; id < world->platform_count; id++) {
        const building_clock_platform_t* p = &world->platforms[id];
        hash = word(word(word(hash, (uint16_t)p->x_start), (uint16_t)p->x_end), (uint16_t)p->surface_y);
    }
    for (unsigned id = 0U; id < world->ladder_count; id++) {
        const building_clock_ladder_t* p = &world->ladders[id];
        hash = word(word(word(hash, (uint16_t)p->x), (uint16_t)p->top_y), (uint16_t)p->bottom_y);
    }
    hash = word(word(hash, world->navigation.node_count), world->navigation.edge_count);
    for (unsigned id = 0U; id < world->navigation.node_count; id++)
        hash = point(hash, world->navigation.nodes[id].position);
    for (unsigned id = 0U; id < world->navigation.edge_count; id++) {
        const building_clock_nav_edge_t* e = &world->navigation.edges[id];
        hash = word(word(word(word(hash, e->from_node_id), e->to_node_id), e->kind), e->traversal_cost);
    }
    return hash;
}

uint32_t building_clock_replay_state_hash(const building_clock_simulation_t* simulation) {
    const building_clock_simulation_state_t* s = &simulation->state;
    uint32_t hash = wide(UINT32_C(2166136261), s->elapsed_ms);
    hash = wide(wide(hash, simulation->worker_random.state), simulation->transition_random.state);
    hash = wide(wide(hash, simulation->animal_random.state), simulation->accident_random.state);
    hash = word(word(hash, s->worker_count), simulation->navigation.active_temp_attachment_mask);
    for (unsigned id = 0U; id < s->worker_count; id++) {
        const building_clock_worker_t* w = &s->workers[id];
        hash = point(hash, w->position);
        hash = word(word(word(hash, w->presence), w->incarnation), w->state);
        hash = word(word(word(hash, w->current_job_id), w->carried_load_id), w->carried_debris_id);
        hash = word(word(word(hash, w->current_node_id), w->reserved_edge_id), w->route_purpose);
        hash = word(word(word(hash, w->rope.phase), w->platform_activity_phase), w->site_activity);
        hash = wide(word(word(hash, w->balance.duration_ms), w->balance.fall_pending), w->drunk_until_ms);
    }
    for (unsigned id = 0U; id < BUILDING_CLOCK_DIGIT_COUNT; id++) {
        const building_clock_digit_state_t* d = &s->digits[id];
        hash = word(word(word(hash, d->current_digit), d->target_digit), d->lifecycle);
        for (unsigned section = 0U; section < d->incoming.section_count; section++) {
            const building_clock_section_state_t* p = &d->incoming.sections[section];
            hash = word(word(word(hash, p->status), p->progress_per_mille), p->assigned_job_id);
        }
    }
    for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_JOBS; id++) {
        const building_clock_job_t* j = &s->jobs[id];
        hash = word(word(word(hash, j->status), j->kind), j->reserved_worker_id);
    }
    for (unsigned id = 0U; id < BUILDING_CLOCK_MAX_LOADS; id++) {
        const building_clock_load_t* load = &s->loads[id];
        hash = point(word(word(hash, load->status), load->carrier_worker_id), load->position);
    }
    hash = word(word(word(hash, s->retaliation.started), s->retaliation.completed), s->retaliation.cancelled);
    hash = word(word(hash, s->accident.deaths), s->accident.replacements);
    hash = word(word(hash, s->balance_events.bottle_hits), s->balance_events.head_hits);
    return hash;
}
