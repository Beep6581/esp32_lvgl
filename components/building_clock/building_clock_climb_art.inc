/* Provisional W2 selection B. Set false to restore the original climb A. */
static const bool USE_RUNG_GRIP_CLIMB = true;
static const unsigned CLIMB_REFERENCE_STUDY = 8U;

typedef struct {
    int x, first_rung, last_rung;
} climbing_ladder_t;

static inline bool climbing_ladder(const building_clock_scene_snapshot_t* scene, const building_clock_worker_t* worker, climbing_ladder_t* out) {
    if (worker->state != BUILDING_CLOCK_WORKER_CLIMB || worker->rope.phase != BUILDING_CLOCK_ROPE_NONE || worker->reserved_edge_id >= scene->world->navigation.edge_count)
        return false;
    const building_clock_nav_edge_t* edge = &scene->world->navigation.edges[worker->reserved_edge_id];
    int top, bottom, rung_offset = 3;
    if (edge->kind == BUILDING_CLOCK_NAV_EDGE_CLIMB && edge->source_kind == BUILDING_CLOCK_NAV_SOURCE_LADDER && edge->source_id < scene->world->ladder_count) {
        const building_clock_ladder_t* ladder = &scene->world->ladders[edge->source_id];
        out->x = ladder->x;
        top = ladder->top_y;
        bottom = ladder->bottom_y;
    } else if (edge->kind == BUILDING_CLOCK_NAV_EDGE_TEMP_CONNECTION && edge->temp_attachment_set_id < scene->world->temp_attachment_set_count) {
        const uint8_t id = edge->temp_attachment_set_id;
        const building_clock_temp_attachment_set_t* attachment = &scene->world->temp_attachment_sets[id];
        if (attachment->anchor_count < 2U || attachment->kind == BUILDING_CLOCK_TEMP_STRUCTURE_PLATFORM)
            return false;
        bool active = false;
        for (uint8_t slot = 0U; slot < BUILDING_CLOCK_MAX_TEMP_STRUCTURES; slot++) {
            const building_clock_temp_structure_t* structure = &scene->state.temp_structures[slot];
            if (structure->attachment_set_id == id && structure->status == BUILDING_CLOCK_TEMP_STRUCTURE_ACTIVE && structure->progress_per_mille == 1000U) {
                active = true;
                break;
            }
        }
        if (!active)
            return false;
        out->x = attachment->anchors[0].x;
        top = attachment->anchors[0].y;
        bottom = attachment->anchors[attachment->anchor_count - 1U].y;
        rung_offset = attachment->kind == BUILDING_CLOCK_TEMP_STRUCTURE_LADDER ? 3 : 4;
    } else {
        return false;
    }
    out->first_rung = top + rung_offset;
    if (out->first_rung >= bottom)
        return false;
    out->last_rung = out->first_rung + (bottom - 1 - out->first_rung) / 7 * 7;
    return true;
}

static inline int climbing_rung(const climbing_ladder_t* ladder, int world_y, int offset) {
    const int value = world_y + offset - ladder->first_rung;
    int index = value / 7;
    if (value < 0 && value % 7 != 0)
        index--;
    int rung = ladder->first_rung + index * 7;
    if (rung < ladder->first_rung)
        rung = ladder->first_rung;
    if (rung > ladder->last_rung)
        rung = ladder->last_rung;
    return rung - world_y;
}

static inline void draw_rung_grip_climb(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, const building_clock_worker_t* worker, const climbing_ladder_t* ladder, int x,
                                        int y, building_clock_draw_color_t uniform, building_clock_draw_color_t sleeve, building_clock_draw_color_t skin) {
    const int world_y = worker->position.y;
    const int lx = x + ladder->x - worker->position.x;
    const bool descending = worker->reserved_destination_node_id < scene->world->navigation.node_count && worker->current_node_id < scene->world->navigation.node_count &&
                            scene->world->navigation.nodes[worker->reserved_destination_node_id].position.y > scene->world->navigation.nodes[worker->current_node_id].position.y;
    const int hand_left = climbing_rung(ladder, world_y, -13) + (descending ? 1 : 0);
    const int hand_right = climbing_rung(ladder, world_y, -9) + (descending ? 1 : 0);
    const int foot_left = climbing_rung(ladder, world_y, 4);
    const int foot_right = climbing_rung(ladder, world_y, 0);
    const int elbow_left_y = (2 * y - 9 + hand_left) / 2 + 2;
    const int elbow_right_y = (2 * y - 9 + hand_right) / 2 + 2;
    draw_limb(renderer, x - 2, y - 9, lx - 6, elbow_left_y, uniform);
    draw_limb(renderer, lx - 6, elbow_left_y, lx - 4, y + hand_left, sleeve);
    fill_rect(renderer, lx - 4, y + hand_left, 2, 2, skin);
    draw_limb(renderer, x + 2, y - 9, lx + 6, elbow_right_y, uniform);
    draw_limb(renderer, lx + 6, elbow_right_y, lx + 4, y + hand_right, sleeve);
    fill_rect(renderer, lx + 4, y + hand_right, 2, 2, skin);
    const int knee_left_y = (2 * y - 5 + foot_left) / 2 - 1;
    const int knee_right_y = (2 * y - 5 + foot_right) / 2 - 1;
    draw_limb(renderer, x - 1, y - 5, lx - 5, knee_left_y, uniform);
    draw_limb(renderer, lx - 5, knee_left_y, lx - 3, y + foot_left, uniform);
    fill_rect(renderer, lx - 4, y + foot_left - 1, 4, 2, COLOR_BOOTS);
    draw_limb(renderer, x + 1, y - 5, lx + 5, knee_right_y, uniform);
    draw_limb(renderer, lx + 5, knee_right_y, lx + 3, y + foot_right, uniform);
    fill_rect(renderer, lx + 2, y + foot_right - 1, 4, 2, COLOR_BOOTS);
}
