#include "building_clock_animals.h"
#include "building_clock_events.h"

#include <stdlib.h>
#include <string.h>

_Static_assert(BUILDING_CLOCK_MAX_NAV_EDGES <= UINT8_MAX, "animal cached edge IDs fit one byte");

static const building_clock_navigation_runtime_t s_no_reservations;
static const uint16_t s_jump_ms = 800U;

building_clock_point_t building_clock_animal_jump_offset(const building_clock_animal_t* animal) {
    if (animal->jump_elapsed_ms == 0U)
        return (building_clock_point_t){0, 0};
    const int t = animal->jump_elapsed_ms;
    const int duration = animal->jump_duration_ms == 0U ? s_jump_ms : animal->jump_duration_ms;
    const int height = 4 * 36 * t * (duration - t) / (duration * duration);
    /* Sideways passes need clearance for both bodies, not just the rails. */
    return animal->jump_side == 0 ? (building_clock_point_t){0, (int16_t)-height} : (building_clock_point_t){(int16_t)(animal->jump_side * height * 40 / 36), 0};
}

static uint8_t platform_at(const building_clock_world_t* world, building_clock_point_t point) {
    for (uint8_t id = 0U; id < world->platform_count; id++) {
        const building_clock_platform_t* p = &world->platforms[id];
        if (point.y == p->surface_y && point.x >= p->x_start && point.x <= p->x_end)
            return id;
    }
    return BUILDING_CLOCK_INVALID_ID;
}

static bool animal_edge(const building_clock_nav_edge_t* edge) {
    return (edge->kind == BUILDING_CLOCK_NAV_EDGE_WALK || edge->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB) && (edge->flags & BUILDING_CLOCK_NAV_EDGE_REQUIRES_TEMP_STRUCTURE) == 0U;
}

static void component(const building_clock_world_t* world, uint8_t start, bool reached[BUILDING_CLOCK_MAX_NAV_NODES]) {
    uint8_t queue[BUILDING_CLOCK_MAX_NAV_NODES];
    unsigned head = 0U, tail = 0U;
    memset(reached, 0, BUILDING_CLOCK_MAX_NAV_NODES * sizeof(*reached));
    reached[start] = true;
    queue[tail++] = start;
    while (head < tail) {
        const uint8_t node = queue[head++];
        for (uint16_t id = 0U; id < world->navigation.edge_count; id++) {
            const building_clock_nav_edge_t* e = &world->navigation.edges[id];
            if (!animal_edge(e) || (e->flags & BUILDING_CLOCK_NAV_EDGE_BIDIRECTIONAL) == 0U)
                continue;
            const uint8_t next = e->from_node_id == node ? e->to_node_id : e->to_node_id == node ? e->from_node_id : BUILDING_CLOCK_INVALID_ID;
            if (next < world->navigation.node_count && !reached[next]) {
                reached[next] = true;
                queue[tail++] = next;
            }
        }
    }
}

static uint8_t far_node(const building_clock_world_t* world, const bool* reached, building_clock_point_t from, building_clock_random_t* random) {
    int best_score = -1;
    uint8_t best = BUILDING_CLOCK_INVALID_ID;
    for (uint8_t id = 0U; id < world->navigation.node_count; id++) {
        const building_clock_point_t p = world->navigation.nodes[id].position;
        if (!reached[id] || platform_at(world, p) == BUILDING_CLOCK_INVALID_ID)
            continue;
        const int score = abs(p.x - from.x) + abs(p.y - from.y) + (int)building_clock_random_bounded(random, 180U);
        if (score > best_score) {
            best = id;
            best_score = score;
        }
    }
    return best;
}

static uint8_t cat_start(const building_clock_world_t* world, const bool* reached, building_clock_point_t cheese, building_clock_random_t* random) {
    uint8_t best = BUILDING_CLOCK_INVALID_ID;
    int best_score = -1;
    const uint8_t surface = platform_at(world, cheese);
    for (uint8_t id = 0U; id < world->navigation.node_count; id++) {
        const building_clock_point_t p = world->navigation.nodes[id].position;
        const int distance = abs(p.x - cheese.x);
        if (!reached[id] || platform_at(world, p) != surface || distance < 64)
            continue;
        const int score = distance + (int)building_clock_random_bounded(random, 64U);
        if (score > best_score) {
            best = id;
            best_score = score;
        }
    }
    /* Prefer a readable entrance on the cheese's platform. Short platforms
     * instead use another real surface in the same permanent component. */
    return best != BUILDING_CLOCK_INVALID_ID ? best : far_node(world, reached, cheese, random);
}

static void pose(building_clock_animal_t* a, building_clock_animal_pose_t next) {
    if (a->pose != next) {
        a->pose = next;
        a->pose_elapsed_ms = 0U;
    }
}

static bool idle(const building_clock_animal_t* a) {
    return a->route_index == a->route_edge_count && !a->local_walk && a->pause_ms == 0U && a->jump_elapsed_ms == 0U;
}

static bool route_to(building_clock_animal_story_t* story, const building_clock_world_t* world, building_clock_animal_t* a, uint8_t destination) {
    building_clock_route_t route;
    const building_clock_route_request_t request = {.start_node_id = a->node_id, .destination_node_id = destination};
    story->routes_planned++;
    if (building_clock_find_route(world, &s_no_reservations, &request, &route) != BUILDING_CLOCK_ROUTE_OK) {
        story->route_failures++;
        return false;
    }
    a->route_edge_count = route.edge_count;
    a->route_index = 0U;
    a->edge_elapsed_ms = 0U;
    a->edge_duration_ms = 0U;
    for (uint8_t id = 0U; id < route.edge_count; id++)
        a->route_edge_ids[id] = (uint8_t)route.edge_ids[id];
    /* Local sniff/eating stances must physically return to their real graph
     * anchor before a new route. No snap back to a platform endpoint. */
    a->local_target = world->navigation.nodes[a->node_id].position;
    a->local_walk = a->position.x != a->local_target.x || a->position.y != a->local_target.y;
    return true;
}

static unsigned unit_ms(const building_clock_animal_story_t* story, bool cat, bool climb) {
    if (story->phase >= BUILDING_CLOCK_ANIMALS_CHASE_CAT)
        return climb ? (cat ? 9U : 10U) : (cat ? 6U : 7U);
    if (story->phase >= BUILDING_CLOCK_ANIMALS_CHASE_MOUSE)
        return climb ? (cat ? 14U : 12U) : (cat ? 8U : 7U);
    return climb ? (cat ? 24U : 20U) : (cat ? 25U : 18U);
}

static void retime_edge(const building_clock_animal_story_t* s, const building_clock_world_t* world, building_clock_animal_t* a, bool cat) {
    if (a->local_walk || a->route_index == a->route_edge_count || a->edge_duration_ms == 0U)
        return;
    const building_clock_nav_edge_t* edge = &world->navigation.edges[a->route_edge_ids[a->route_index]];
    const building_clock_point_t from = world->navigation.nodes[edge->from_node_id].position, to = world->navigation.nodes[edge->to_node_id].position;
    const unsigned length = (unsigned)(abs(to.x - from.x) + abs(to.y - from.y));
    const uint16_t duration = (uint16_t)(length != 0U ? length * unit_ms(s, cat, edge->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB) : 1U);
    a->edge_elapsed_ms = (uint16_t)((uint32_t)a->edge_elapsed_ms * duration / a->edge_duration_ms);
    a->edge_duration_ms = duration;
}

static building_clock_point_t heading(const building_clock_world_t* world, const building_clock_animal_t* a) {
    building_clock_point_t delta = {0, 0};
    if (a->pause_ms != 0U)
        return delta;
    if (a->local_walk)
        delta.x = a->local_target.x < a->position.x ? -1 : 1;
    else if (a->route_index < a->route_edge_count) {
        const building_clock_nav_edge_t* edge = &world->navigation.edges[a->route_edge_ids[a->route_index]];
        const uint8_t next = edge->from_node_id == a->node_id ? edge->to_node_id : edge->from_node_id;
        const building_clock_point_t p = world->navigation.nodes[next].position;
        delta.x = p.x == a->position.x ? 0 : p.x < a->position.x ? -1 : 1;
        delta.y = p.y == a->position.y ? 0 : p.y < a->position.y ? -1 : 1;
    }
    return delta;
}

static int8_t ladder_exit_side(const building_clock_world_t* world, const building_clock_animal_t* a) {
    uint8_t node = a->node_id;
    for (uint8_t index = a->route_index; index < a->route_edge_count; index++) {
        const building_clock_nav_edge_t* edge = &world->navigation.edges[a->route_edge_ids[index]];
        const uint8_t next = edge->from_node_id == node ? edge->to_node_id : edge->from_node_id;
        const int dx = world->navigation.nodes[next].position.x - world->navigation.nodes[node].position.x;
        if (edge->kind == BUILDING_CLOCK_NAV_EDGE_WALK && dx != 0)
            return dx > 0 ? 1 : -1;
        node = next;
    }
    return a->position.x < BUILDING_CLOCK_WORLD_WIDTH / 2 ? 1 : -1;
}

static void leave_landing_clear(const building_clock_world_t* world, const building_clock_animal_t* fleeing, building_clock_animal_t* pursuing) {
    const int dx = pursuing->position.x - fleeing->position.x;
    if (abs(dx) >= 24) {
        pose(pursuing, BUILDING_CLOCK_ANIMAL_ALERT);
        pursuing->facing = dx < 0 ? 1 : -1;
        pursuing->pause_ms = 150U;
        return;
    }
    if (pursuing->local_walk && abs(pursuing->local_target.x - fleeing->position.x) >= 24)
        return;
    const uint8_t surface = platform_at(world, pursuing->position);
    uint8_t safe = BUILDING_CLOCK_INVALID_ID;
    int best = INT16_MAX;
    for (uint8_t node = 0U; node < world->navigation.node_count; node++) {
        const building_clock_point_t point = world->navigation.nodes[node].position;
        const int side = point.x - fleeing->position.x;
        if (platform_at(world, point) != surface || abs(side) < 24 || (dx != 0 && side * dx < 0))
            continue;
        const int distance = abs(point.x - pursuing->position.x);
        if (distance < best) {
            best = distance;
            safe = node;
        }
    }
    if (safe == BUILDING_CLOCK_INVALID_ID)
        return;
    /* A short real backstep, not an offset sprite: re-anchor on this same
     * continuous platform, then resume the interrupted pursuit leg. */
    pursuing->node_id = safe;
    pursuing->route_index = pursuing->route_edge_count = 0U;
    pursuing->edge_elapsed_ms = pursuing->edge_duration_ms = 0U;
    pursuing->local_target = world->navigation.nodes[safe].position;
    pursuing->local_walk = pursuing->position.x != pursuing->local_target.x;
    pursuing->pause_ms = 0U;
    if (pursuing->waypoint != 0U)
        pursuing->waypoint--;
}

static void evade_pursuer(building_clock_animal_story_t* s, const building_clock_world_t* world) {
    if (s->phase < BUILDING_CLOCK_ANIMALS_CHASE_MOUSE || !s->mouse.visible || !s->cat.visible)
        return;
    const bool cat_flees = s->mouse_enlarged;
    building_clock_animal_t* fleeing = cat_flees ? &s->cat : &s->mouse;
    building_clock_animal_t* pursuing = cat_flees ? &s->mouse : &s->cat;
    if (fleeing->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP || pursuing->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP)
        return;
    const building_clock_point_t f = heading(world, fleeing), p = heading(world, pursuing);
    const int dx = fleeing->position.x - pursuing->position.x, dy = fleeing->position.y - pursuing->position.y;
    const bool ladder = f.y != 0 || p.y != 0;
    const bool running = s->phase == BUILDING_CLOCK_ANIMALS_CHASE_MOUSE || s->phase >= BUILDING_CLOCK_ANIMALS_CHASE_CAT;
    const bool landing_soon = fleeing->jump_elapsed_ms == 0U || (fleeing->jump_elapsed_ms > fleeing->jump_duration_ms / 2U && building_clock_animal_jump_offset(fleeing).y > -20);
    if (running && landing_soon &&
        ((p.x != 0 && dx * p.x > 0 && abs(dx) < 32 && abs(dy) < 24 && (f.x == p.x || f.x == 0)) ||
         (p.y != 0 && dy * p.y > 0 && abs(dy) < 32 && abs(dx) < 18 && (f.y == p.y || f.y == 0 || fleeing->jump_elapsed_ms != 0U)))) {
        /* Do not run into a back that has paused at a junction. A turn toward
         * the pursuer is different: that is the escapee's cue to leap. */
        pose(pursuing, platform_at(world, pursuing->position) != BUILDING_CLOCK_INVALID_ID ? BUILDING_CLOCK_ANIMAL_ALERT : BUILDING_CLOCK_ANIMAL_CLIMB);
        pursuing->pause_ms = 100U;
        return;
    }
    if (fleeing->jump_elapsed_ms != 0U) {
        const bool landing =
            !fleeing->local_walk && (fleeing->route_index == fleeing->route_edge_count || world->navigation.edges[fleeing->route_edge_ids[fleeing->route_index]].kind == BUILDING_CLOCK_NAV_EDGE_CLIMB);
        if (fleeing->jump_side == 0 && landing && building_clock_animal_jump_offset(fleeing).y <= -20)
            pursuing->pause_ms = 0U; /* Let it pass underneath and take the ladder. */
        return;
    }
    if (f.y != 0 && dy * f.y > 0 && platform_at(world, pursuing->position) != BUILDING_CLOCK_INVALID_ID) {
        if (abs(dx) < 32 && abs(dy) < 24) {
            pose(pursuing, BUILDING_CLOCK_ANIMAL_ALERT);
            pursuing->pause_ms = 150U;
        }
        return; /* Already climbing clear; jumping upward could re-enter the platform. */
    }
    if (f.y != 0 && abs(dx) <= 80 && fleeing->route_index < fleeing->route_edge_count && platform_at(world, pursuing->position) != BUILDING_CLOCK_INVALID_ID) {
        const building_clock_nav_edge_t* edge = &world->navigation.edges[fleeing->route_edge_ids[fleeing->route_index]];
        const uint8_t next = edge->from_node_id == fleeing->node_id ? edge->to_node_id : edge->from_node_id;
        if (world->navigation.nodes[next].position.y == pursuing->position.y) {
            leave_landing_clear(world, fleeing, pursuing);
            return;
        }
    }
    if (f.x != 0 && f.y == 0 && p.y != 0 && abs(dx) <= 80 && abs(dy) <= 48) {
        /* At a ladder junction let the escapee reach the rails first. Starting
         * the arc while it is still approaching would land it on the climber. */
        pursuing->pause_ms = 150U;
        return;
    }
    if (f.y != 0 && platform_at(world, pursuing->position) != BUILDING_CLOCK_INVALID_ID)
        return;
    const bool overtaking = (f.x != 0 && f.x == p.x && dx * f.x < 0) || (f.y != 0 && f.y == p.y && dy * f.y < 0);
    if ((!overtaking && dx * (f.x - p.x) + dy * (f.y - p.y) >= 0) || (ladder ? abs(dx) > 18 || abs(dy) > 48 : abs(dx) > 32 || abs(dy) > 8))
        return;
    /* Take off before the silhouettes meet. A ladder encounter arcs around
     * the rails; on a platform the same timed parabola clears the pursuer. */
    fleeing->jump_elapsed_ms = 1U;
    fleeing->jump_side = ladder ? ladder_exit_side(world, fleeing) : 0;
    const unsigned unit = unit_ms(s, cat_flees, ladder);
    retime_edge(s, world, fleeing, cat_flees);
    unsigned duration = ladder ? ((unsigned)abs(dy) + 32U) * unit : s_jump_ms;
    if (duration < (ladder ? 250U : s_jump_ms))
        duration = ladder ? 250U : s_jump_ms;
    if (duration > 2200U)
        duration = 2200U;
    fleeing->jump_duration_ms = (uint16_t)duration;
    /* The pursuer flinches or grips its rung as the other animal leaps past.
     * This also keeps a shared turnaround from becoming a mid-air pile-up.
     * Do not accelerate vertical climbing to fake a pass. */
    pose(pursuing, p.y != 0 ? BUILDING_CLOCK_ANIMAL_CLIMB : BUILDING_CLOCK_ANIMAL_ALERT);
    pursuing->pause_ms = (uint16_t)(duration + 250U);
    if (cat_flees)
        s->cat_jumps++;
    else
        s->mouse_jumps++;
}

static void advance_animal(building_clock_animal_story_t* story, const building_clock_world_t* world, building_clock_animal_t* a, bool cat, uint32_t delta) {
    if (!a->visible)
        return;
    a->pose_elapsed_ms = (uint16_t)(a->pose_elapsed_ms + delta);
    if (a->jump_elapsed_ms != 0U)
        a->jump_elapsed_ms = a->jump_elapsed_ms + delta >= a->jump_duration_ms ? 0U : (uint16_t)(a->jump_elapsed_ms + delta);
    if (a->pause_ms > 0U) {
        a->pause_ms = (uint16_t)(delta >= a->pause_ms ? 0U : a->pause_ms - delta);
        return;
    }
    /* First clear the other animal's head, then carry the leap forward. */
    if (a->jump_elapsed_ms != 0U && a->jump_side == 0 && a->jump_elapsed_ms <= 75U)
        return;
    uint32_t remaining = delta;
    while (remaining > 0U && (a->local_walk || a->route_index < a->route_edge_count)) {
        const building_clock_point_t before = a->position;
        if (a->local_walk) {
            const int direction = a->local_target.x < a->position.x ? -1 : 1;
            const unsigned leap = a->jump_elapsed_ms != 0U && a->jump_side == 0 ? 2U : 1U;
            unsigned step = remaining * leap / unit_ms(story, cat, false);
            if (step == 0U)
                step = 1U;
            if (step > (unsigned)abs(a->local_target.x - a->position.x))
                step = (unsigned)abs(a->local_target.x - a->position.x);
            a->position.x = (int16_t)(a->position.x + direction * (int)step);
            a->facing = (int8_t)direction;
            a->local_walk = a->position.x != a->local_target.x;
            remaining = 0U;
            pose(a, story->phase >= BUILDING_CLOCK_ANIMALS_CHASE_MOUSE ? BUILDING_CLOCK_ANIMAL_RUN : BUILDING_CLOCK_ANIMAL_WALK);
        } else {
            const building_clock_nav_edge_t* edge = &world->navigation.edges[a->route_edge_ids[a->route_index]];
            const uint8_t next = edge->from_node_id == a->node_id ? edge->to_node_id : edge->from_node_id;
            const building_clock_point_t from = world->navigation.nodes[a->node_id].position, to = world->navigation.nodes[next].position;
            const bool climb = edge->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB;
            if (climb && to.y > from.y && a->jump_elapsed_ms != 0U && a->jump_side == 0)
                break; /* Land before going down; jumping onto an upward ladder is fine. */
            const building_clock_animal_t* other = cat ? &story->mouse : &story->cat;
            if (climb && a->edge_duration_ms == 0U && other->visible && other->jump_elapsed_ms == 0U && other->position.x == from.x && (other->position.y - from.y) * (to.y - from.y) > 0 &&
                heading(world, other).y * (to.y - from.y) > 0 && abs(other->position.y - from.y) < 24)
                break; /* Let the previous climber clear the ladder entrance. */
            if (a->edge_duration_ms == 0U) {
                unsigned duration = (unsigned)(abs(to.x - from.x) + abs(to.y - from.y)) * unit_ms(story, cat, climb);
                /* Semantic nodes a pixel apart must not each impose a whole
                 * 50-ms tick. Motion is distance-based, even through junctions. */
                if (duration == 0U)
                    duration = 1U;
                a->edge_duration_ms = (uint16_t)duration;
                if (climb)
                    story->ladders_used++;
            }
            /* A running leap has its own horizontal takeoff speed, enough to
             * clear even a pursuer moving in the same direction. Ground speed
             * and ladder traversal remain unchanged. */
            const uint32_t leap = !climb && a->jump_elapsed_ms != 0U && a->jump_side == 0 ? 2U : 1U;
            const uint32_t available = (uint32_t)(a->edge_duration_ms - a->edge_elapsed_ms);
            const uint32_t needed = (available + leap - 1U) / leap;
            const uint32_t consumed = remaining < needed ? remaining : needed;
            const uint32_t progressed = consumed * leap < available ? consumed * leap : available;
            a->edge_elapsed_ms = (uint16_t)(a->edge_elapsed_ms + progressed);
            a->position.x = (int16_t)(from.x + (to.x - from.x) * (int)a->edge_elapsed_ms / (int)a->edge_duration_ms);
            a->position.y = (int16_t)(from.y + (to.y - from.y) * (int)a->edge_elapsed_ms / (int)a->edge_duration_ms);
            if (to.x != from.x)
                a->facing = to.x > from.x ? 1 : -1;
            a->climb_direction = to.y > from.y ? 1 : -1;
            pose(a, climb ? BUILDING_CLOCK_ANIMAL_CLIMB : story->phase >= BUILDING_CLOCK_ANIMALS_CHASE_MOUSE ? BUILDING_CLOCK_ANIMAL_RUN : BUILDING_CLOCK_ANIMAL_WALK);
            remaining -= consumed;
            if (a->edge_elapsed_ms == a->edge_duration_ms) {
                a->node_id = next;
                a->route_index++;
                a->edge_elapsed_ms = a->edge_duration_ms = 0U;
            }
        }
        a->gait_units = (uint16_t)(a->gait_units + (unsigned)(abs(a->position.x - before.x) + abs(a->position.y - before.y)));
    }
}

static void phase(building_clock_animal_story_t* story, building_clock_animal_story_phase_t next) {
    story->phase = next;
    story->phase_elapsed_ms = 0U;
}

static void pause_animal(building_clock_animal_t* a, building_clock_animal_pose_t next, uint16_t ms) {
    pose(a, next);
    a->pause_ms = ms;
}

void building_clock_animals_init(building_clock_simulation_t* simulation, const building_clock_world_t* world) {
    building_clock_random_init(&simulation->animal_random, world->replay.cosmetic_seed);
    simulation->animals_enabled = true;
    simulation->state.animals.next_start_ms = simulation->state.elapsed_ms + building_clock_event_delay(&simulation->animal_random, building_clock_event_defaults.animal_interval_ms);
    simulation->state.animals.dropper_worker_id = BUILDING_CLOCK_INVALID_ID;
}

bool building_clock_animals_trigger(building_clock_simulation_t* simulation, const building_clock_world_t* world) {
    building_clock_animal_story_t* story = &simulation->state.animals;
    if (story->phase != BUILDING_CLOCK_ANIMALS_DORMANT)
        return false;
    const uint8_t first = (uint8_t)building_clock_random_bounded(&simulation->animal_random, simulation->state.worker_count);
    bool reached[BUILDING_CLOCK_MAX_NAV_NODES];
    uint8_t worker_id = BUILDING_CLOCK_INVALID_ID, cheese_node = BUILDING_CLOCK_INVALID_ID, platform_id = BUILDING_CLOCK_INVALID_ID;
    uint16_t ladder = BUILDING_CLOCK_INVALID_EDGE_ID;
    for (uint8_t offset = 0U; offset < simulation->state.worker_count; offset++) {
        const uint8_t id = (uint8_t)((first + offset) % simulation->state.worker_count);
        const building_clock_worker_t* w = &simulation->state.workers[id];
        if (w->presence != BUILDING_CLOCK_WORKER_PRESENT || w->current_job_id != BUILDING_CLOCK_INVALID_ID || w->site_activity != BUILDING_CLOCK_UPKEEP_NONE ||
            w->rope.phase != BUILDING_CLOCK_ROPE_NONE || w->carried_load_id != BUILDING_CLOCK_INVALID_ID || w->carried_debris_id != BUILDING_CLOCK_INVALID_ID)
            continue;
        const uint8_t p = platform_at(world, w->position);
        if (p == BUILDING_CLOCK_INVALID_ID || world->platforms[p].x_end - world->platforms[p].x_start < 64)
            continue;
        cheese_node = BUILDING_CLOCK_INVALID_ID;
        int best = INT16_MAX;
        for (uint8_t node = 0U; node < world->navigation.node_count; node++) {
            const building_clock_point_t point = world->navigation.nodes[node].position;
            if (platform_at(world, point) == p && abs(point.x - w->position.x) < best) {
                cheese_node = node;
                best = abs(point.x - w->position.x);
            }
        }
        if (cheese_node == BUILDING_CLOCK_INVALID_ID)
            continue;
        component(world, cheese_node, reached);
        const uint16_t start = (uint16_t)building_clock_random_bounded(&simulation->animal_random, world->navigation.edge_count);
        for (uint16_t n = 0U; n < world->navigation.edge_count; n++) {
            const uint16_t e = (uint16_t)((start + n) % world->navigation.edge_count);
            const building_clock_nav_edge_t* edge = &world->navigation.edges[e];
            if (animal_edge(edge) && edge->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB && reached[edge->from_node_id] && reached[edge->to_node_id]) {
                ladder = e;
                break;
            }
        }
        if (ladder != BUILDING_CLOCK_INVALID_EDGE_ID) {
            worker_id = id;
            platform_id = p;
            break;
        }
    }
    if (worker_id == BUILDING_CLOCK_INVALID_ID)
        return false;
    const uint32_t started = story->sequences_started + 1U, completed = story->sequences_completed, queries = story->routes_planned, failures = story->route_failures;
    memset(story, 0, sizeof(*story));
    story->sequences_started = started;
    story->sequences_completed = completed;
    story->routes_planned = queries;
    story->route_failures = failures;
    story->started_ms = simulation->state.elapsed_ms;
    story->dropper_worker_id = worker_id;
    story->cheese_platform_id = platform_id;
    story->cheese_node_id = cheese_node;
    const building_clock_worker_t* w = &simulation->state.workers[worker_id];
    const building_clock_platform_t* p = &world->platforms[platform_id];
    int facing = w->facing == BUILDING_CLOCK_FACING_LEFT ? -1 : 1;
    if (w->position.x + facing * 22 < p->x_start + 8 || w->position.x + facing * 22 > p->x_end - 8)
        facing = -facing;
    int x = w->position.x + facing * 22;
    if (x < p->x_start + 8)
        x = p->x_start + 8;
    if (x > p->x_end - 8)
        x = p->x_end - 8;
    story->cheese_position = (building_clock_point_t){(int16_t)x, p->surface_y};
    story->drop_origin = (building_clock_point_t){(int16_t)(w->position.x + facing * 5), (int16_t)(w->position.y - 7)};
    story->cheese_present = true;
    story->mouse_delay_ms = building_clock_random_range(&simulation->animal_random, 1500U, 8001U);
    const building_clock_nav_edge_t* climb = &world->navigation.edges[ladder];
    const building_clock_point_t a = world->navigation.nodes[climb->from_node_id].position, b = world->navigation.nodes[climb->to_node_id].position;
    story->waypoints[0] = abs(a.y - p->surface_y) > abs(b.y - p->surface_y) ? climb->from_node_id : climb->to_node_id;
    story->waypoints[1] = far_node(world, reached, world->navigation.nodes[story->waypoints[0]].position, &simulation->animal_random);
    story->waypoints[2] = story->waypoints[0] == climb->from_node_id ? climb->to_node_id : climb->from_node_id;
    story->waypoints[3] = cheese_node;
    story->waypoints[4] = far_node(world, reached, story->cheese_position, &simulation->animal_random);
    story->waypoints[5] = far_node(world, reached, world->navigation.nodes[story->waypoints[4]].position, &simulation->animal_random);
    story->mouse.node_id = far_node(world, reached, story->cheese_position, &simulation->animal_random);
    story->cat.node_id = cat_start(world, reached, story->cheese_position, &simulation->animal_random);
    story->mouse.position = world->navigation.nodes[story->mouse.node_id].position;
    story->cat.position = world->navigation.nodes[story->cat.node_id].position;
    story->mouse.facing = story->cat.facing = 1;
    /* Choose an actual outer platform endpoint. The final off-screen movement
     * is a small running leap, not a fabricated walkable edge across a gap. */
    int exit_score = INT16_MAX;
    story->exit_direction = building_clock_random_bounded(&simulation->animal_random, 2U) == 0U ? -1 : 1;
    for (uint8_t node = 0U; node < world->navigation.node_count; node++) {
        const building_clock_point_t point = world->navigation.nodes[node].position;
        const uint8_t surface = platform_at(world, point);
        if (!reached[node] || surface == BUILDING_CLOCK_INVALID_ID)
            continue;
        const int distance = story->exit_direction < 0 ? world->platforms[surface].x_start : BUILDING_CLOCK_WORLD_WIDTH - world->platforms[surface].x_end;
        const int local = story->exit_direction < 0 ? point.x - world->platforms[surface].x_start : world->platforms[surface].x_end - point.x;
        const int score = distance * 4 + local;
        if (score < exit_score) {
            exit_score = score;
            story->exit_node_id = node;
            story->exit_platform_id = surface;
        }
    }
    phase(story, BUILDING_CLOCK_ANIMALS_DROP);
    return true;
}

void building_clock_animals_cancel(building_clock_simulation_t* simulation) {
    building_clock_animal_story_t* s = &simulation->state.animals;
    s->phase = BUILDING_CLOCK_ANIMALS_DORMANT;
    s->cheese_present = false;
    s->mouse.visible = s->cat.visible = false;
    s->mouse.route_edge_count = s->mouse.route_index = s->cat.route_edge_count = s->cat.route_index = 0U;
    s->mouse.local_walk = s->cat.local_walk = false;
    s->mouse.jump_elapsed_ms = s->cat.jump_elapsed_ms = 0U;
    s->dropper_worker_id = BUILDING_CLOCK_INVALID_ID;
    s->next_start_ms = simulation->state.elapsed_ms + building_clock_event_defaults.animal_interval_ms;
}

static bool journey(building_clock_animal_story_t* s, const building_clock_world_t* world, building_clock_animal_t* a, bool reverse) {
    /* Keep following real routes during a leap; stopping at a short ladder's
     * waypoint can otherwise leave the landing directly on the pursuer. */
    if (a->route_index != a->route_edge_count || a->local_walk || a->pause_ms != 0U)
        return false;
    if (a->waypoint >= 4U)
        return a->jump_elapsed_ms == 0U;
    static const uint8_t backwards[4] = {4, 5, 0, 0};
    const uint8_t destination = reverse ? a->waypoint == 3U ? s->exit_node_id : s->waypoints[backwards[a->waypoint]] : s->waypoints[a->waypoint];
    if (!route_to(s, world, a, destination))
        return false;
    a->waypoint++;
    if (s->mouse.jump_elapsed_ms == 0U && s->cat.jump_elapsed_ms == 0U)
        pause_animal(a, BUILDING_CLOCK_ANIMAL_SKID, 150U);
    return false;
}

static void local_to(building_clock_animal_t* a, building_clock_point_t target) {
    a->local_target = target;
    a->local_walk = a->position.x != target.x;
}

static void flee_from(building_clock_animal_story_t* s, const building_clock_world_t* world) {
    building_clock_animal_t* c = &s->cat;
    const building_clock_point_t mouse = s->mouse.position;
    /* Reverse an unfinished edge in place if its other end leads farther from
     * the mouse. The elapsed complement preserves the current physical point. */
    if (!c->local_walk && c->route_index < c->route_edge_count) {
        const uint8_t edge_id = c->route_edge_ids[c->route_index];
        const building_clock_nav_edge_t* edge = &world->navigation.edges[edge_id];
        const uint8_t next = edge->from_node_id == c->node_id ? edge->to_node_id : edge->from_node_id;
        const building_clock_point_t from = world->navigation.nodes[c->node_id].position, to = world->navigation.nodes[next].position;
        if (c->edge_duration_ms != 0U && abs(from.x - mouse.x) + abs(from.y - mouse.y) > abs(to.x - mouse.x) + abs(to.y - mouse.y)) {
            c->node_id = next;
            c->edge_elapsed_ms = (uint16_t)(c->edge_duration_ms - c->edge_elapsed_ms);
        }
        c->route_edge_ids[0] = edge_id;
        c->route_index = 0U;
        c->route_edge_count = 1U;
    } else {
        const uint8_t surface = platform_at(world, c->position);
        const int away = c->position.x < mouse.x ? -1 : 1;
        uint8_t near = c->node_id, far = c->node_id;
        int nearest = INT16_MAX, farthest = -1;
        for (uint8_t node = 0U; node < world->navigation.node_count; node++) {
            const building_clock_point_t point = world->navigation.nodes[node].position;
            const int distance = (point.x - c->position.x) * away;
            if (platform_at(world, point) != surface || distance < 0)
                continue;
            if (distance < nearest) {
                near = node;
                nearest = distance;
            }
            if (distance > farthest) {
                far = node;
                farthest = distance;
            }
        }
        c->route_index = c->route_edge_count = 0U;
        c->edge_elapsed_ms = c->edge_duration_ms = 0U;
        if (farthest >= 0) {
            c->node_id = near;
            local_to(c, world->navigation.nodes[near].position);
            s->waypoints[5] = s->waypoints[4];
            s->waypoints[4] = far;
        }
    }
    s->mouse.waypoint = c->waypoint = 0U;
    c->pause_ms = 0U;
    s->mouse.pause_ms = 600U;
}

static void exit_animal(building_clock_animal_story_t* s, const building_clock_world_t* world, building_clock_animal_t* a, uint32_t delta) {
    if (!a->visible)
        return;
    if (a->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP) {
        a->edge_elapsed_ms = (uint16_t)(a->edge_elapsed_ms + delta);
        const int t = a->edge_elapsed_ms;
        a->position.x = (int16_t)(a->local_target.x + s->exit_direction * t * 180 / 1000);
        a->position.y = (int16_t)(a->local_target.y + (t * t * 120 - t * 60000) / 1000000);
        a->facing = s->exit_direction;
        if (a->position.x < -24 || a->position.x > BUILDING_CLOCK_WORLD_WIDTH + 24) {
            a->visible = false;
            s->animals_exited++;
        }
        return;
    }
    if (idle(a)) {
        const building_clock_platform_t* p = &world->platforms[s->exit_platform_id];
        const building_clock_point_t end = {s->exit_direction < 0 ? p->x_start : p->x_end, p->surface_y};
        if (a->position.x != end.x)
            local_to(a, end);
        else {
            pose(a, BUILDING_CLOCK_ANIMAL_EXIT_JUMP);
            a->local_target = end;
            a->edge_elapsed_ms = 0U;
        }
    }
}

void building_clock_animals_step(building_clock_simulation_t* simulation, const building_clock_world_t* world, uint32_t elapsed_ms) {
    building_clock_animal_story_t* s = &simulation->state.animals;
    if (s->phase == BUILDING_CLOCK_ANIMALS_DORMANT) {
        if (simulation->animals_enabled && simulation->state.elapsed_ms >= s->next_start_ms && !building_clock_animals_trigger(simulation, world))
            s->next_start_ms = simulation->state.elapsed_ms + 1000U;
        return;
    }
    s->elapsed_ms += elapsed_ms;
    s->phase_elapsed_ms += elapsed_ms;
    const uint32_t time = s->phase_elapsed_ms;
    building_clock_animal_t* m = &s->mouse;
    building_clock_animal_t* c = &s->cat;
    switch (s->phase) {
    case BUILDING_CLOCK_ANIMALS_DROP:
        if (time >= 600U)
            phase(s, BUILDING_CLOCK_ANIMALS_WAIT_MOUSE);
        break;
    case BUILDING_CLOCK_ANIMALS_WAIT_MOUSE:
        if (time >= s->mouse_delay_ms) {
            m->visible = true;
            pause_animal(m, BUILDING_CLOCK_ANIMAL_PEEK, 700U);
            (void)route_to(s, world, m, s->waypoints[2]);
            phase(s, BUILDING_CLOCK_ANIMALS_EXPLORE);
        }
        break;
    case BUILDING_CLOCK_ANIMALS_EXPLORE:
        if (idle(m)) {
            if (m->waypoint == 0U && time < 14000U) {
                m->waypoint = 1U;
                pause_animal(m, BUILDING_CLOCK_ANIMAL_SNIFF, 1200U);
                (void)route_to(s, world, m, s->cheese_node_id);
            } else {
                c->visible = true;
                pause_animal(c, BUILDING_CLOCK_ANIMAL_PEEK, 800U);
                (void)route_to(s, world, c, s->cheese_node_id);
                pause_animal(m, BUILDING_CLOCK_ANIMAL_SNIFF, 2000U);
                phase(s, BUILDING_CLOCK_ANIMALS_SEARCH);
            }
        }
        break;
    case BUILDING_CLOCK_ANIMALS_SEARCH:
        if (c->position.y == m->position.y && abs(c->position.x - m->position.x) < 40)
            pause_animal(c, BUILDING_CLOCK_ANIMAL_SNIFF, 100U);
        if (time >= 8000U && (idle(c) || (c->position.y == m->position.y && abs(c->position.x - m->position.x) < 65) || time >= 22000U)) {
            pause_animal(c, BUILDING_CLOCK_ANIMAL_ALERT, 1000U);
            pause_animal(m, BUILDING_CLOCK_ANIMAL_ALERT, 1000U);
            m->facing = c->position.x < m->position.x ? -1 : 1;
            c->facing = m->position.x < c->position.x ? -1 : 1;
            phase(s, BUILDING_CLOCK_ANIMALS_ALERT);
        } else if (idle(c)) {
            pause_animal(c, BUILDING_CLOCK_ANIMAL_SNIFF, 900U);
        }
        break;
    case BUILDING_CLOCK_ANIMALS_ALERT:
        if (time >= 1000U) {
            m->waypoint = c->waypoint = 0U;
            /* The old search destination is obsolete. Finish only the active
             * edge, then actually pursue the mouse's first chase waypoint. */
            if (c->route_index < c->route_edge_count) {
                c->route_edge_ids[0] = c->route_edge_ids[c->route_index];
                c->route_index = 0U;
                c->route_edge_count = 1U;
            }
            c->pause_ms = 650U;
            phase(s, BUILDING_CLOCK_ANIMALS_CHASE_MOUSE);
            retime_edge(s, world, m, false);
            retime_edge(s, world, c, true);
        }
        break;
    case BUILDING_CLOCK_ANIMALS_CHASE_MOUSE: {
        const bool arrived = journey(s, world, m, false);
        (void)journey(s, world, c, false);
        if (arrived) {
            const int approach = s->cheese_position.x >= world->navigation.nodes[s->cheese_node_id].position.x ? 1 : -1;
            const building_clock_point_t eating = {(int16_t)(s->cheese_position.x - approach * 6), s->cheese_position.y};
            if (m->position.x != eating.x)
                local_to(m, eating);
            else {
                m->facing = (int8_t)approach;
                pose(m, BUILDING_CLOCK_ANIMAL_EAT);
                phase(s, BUILDING_CLOCK_ANIMALS_EAT);
            }
        }
        break;
    }
    case BUILDING_CLOCK_ANIMALS_EAT:
        (void)journey(s, world, c, false);
        if (time >= 1200U) {
            s->cheese_present = false;
            m->facing = c->position.x < m->position.x ? -1 : 1;
            pose(m, BUILDING_CLOCK_ANIMAL_ROAR);
            phase(s, BUILDING_CLOCK_ANIMALS_TRANSFORM);
        }
        break;
    case BUILDING_CLOCK_ANIMALS_TRANSFORM: {
        (void)journey(s, world, c, false);
        const bool notices_growth = abs(c->position.x - m->position.x) < 110 && abs(c->position.y - m->position.y) <= 16;
        if (time >= 600U) {
            s->mouse_enlarged = true;
            /* React to the growth, not to a mouse quietly eating beside us. */
            if (notices_growth)
                pause_animal(c, BUILDING_CLOCK_ANIMAL_ALERT, 100U);
        }
        /* Let a distant cat discover the already enlarged mouse. The meal and
         * flash never wait; only the subsequent startled encounter does. */
        if (time >= 1800U && (notices_growth || time >= 16000U)) {
            m->facing = c->position.x < m->position.x ? -1 : 1;
            c->facing = m->position.x < c->position.x ? -1 : 1;
            pause_animal(c, BUILDING_CLOCK_ANIMAL_ALERT, 1100U);
            phase(s, BUILDING_CLOCK_ANIMALS_STARTLED);
        }
        break;
    }
    case BUILDING_CLOCK_ANIMALS_STARTLED:
        if (time >= 1100U) {
            flee_from(s, world);
            phase(s, BUILDING_CLOCK_ANIMALS_CHASE_CAT);
            retime_edge(s, world, c, true);
        }
        break;
    case BUILDING_CLOCK_ANIMALS_CHASE_CAT:
        if (c->visible) {
            if (c->pose == BUILDING_CLOCK_ANIMAL_EXIT_JUMP || (c->waypoint >= 4U && idle(c)))
                exit_animal(s, world, c, elapsed_ms);
            else
                (void)journey(s, world, c, true);
        }
        (void)journey(s, world, m, true);
        if (m->waypoint >= 4U && idle(m))
            phase(s, BUILDING_CLOCK_ANIMALS_EXIT);
        break;
    case BUILDING_CLOCK_ANIMALS_EXIT:
        exit_animal(s, world, c, elapsed_ms);
        exit_animal(s, world, m, elapsed_ms);
        if (!c->visible && !m->visible) {
            s->sequences_completed++;
            building_clock_animals_cancel(simulation);
            s->next_start_ms = s->started_ms + building_clock_event_delay(&simulation->animal_random, building_clock_event_defaults.animal_interval_ms);
        }
        break;
    default:
        break;
    }
    evade_pursuer(s, world);
    if (m->pose != BUILDING_CLOCK_ANIMAL_EXIT_JUMP)
        advance_animal(s, world, m, false, elapsed_ms);
    if (c->pose != BUILDING_CLOCK_ANIMAL_EXIT_JUMP)
        advance_animal(s, world, c, true, elapsed_ms);
}
