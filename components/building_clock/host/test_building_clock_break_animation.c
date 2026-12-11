/* Exercise the real viewer, not a second implementation of its animations. */
#ifdef NDEBUG
#undef NDEBUG /* Keep these checks active in optimized viewer builds too. */
#endif
#define main building_clock_viewer_main
#include "building_clock_viewer.c"
#undef main
#include "building_clock_events.h"
#include <assert.h>
#include <limits.h>

static void prepare_break_scene(building_clock_scene_snapshot_t* scene, building_clock_world_t* world) {
    memset(world, 0, sizeof(*world));
    memset(scene, 0, sizeof(*scene));
    scene->world = world;
    world->platform_count = 3U;
    world->platforms[0] = (building_clock_platform_t){.x_start = 20, .x_end = 230, .surface_y = 150};
    world->platforms[1] = (building_clock_platform_t){.x_start = 250, .x_end = 420, .surface_y = 150};
    world->platforms[2] = (building_clock_platform_t){.x_start = 10, .x_end = 465, .surface_y = 320};
    scene->state.worker_count = 4U;
    for (uint8_t id = 0U; id < scene->state.worker_count; id++) {
        building_clock_worker_t* worker = &scene->state.workers[id];
        worker->state = (id & 1U) == 0U ? BUILDING_CLOCK_WORKER_SMOKE : BUILDING_CLOCK_WORKER_DRINK;
        worker->facing = id < 2U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT;
        worker->position = (building_clock_point_t){(int16_t)(id == 3U ? 414 : 65 + id * 100U), 150};
        worker->current_job_id = BUILDING_CLOCK_INVALID_ID;
        worker->reserved_edge_id = BUILDING_CLOCK_INVALID_EDGE_ID;
        worker->carried_load_id = BUILDING_CLOCK_INVALID_ID;
        worker->carried_debris_id = BUILDING_CLOCK_INVALID_ID;
        scene->worker_presentation_positions[id] = worker->position;
    }
}

static void render_break_scene(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, uint32_t ms) {
    scene->state.elapsed_ms = ms;
    set_color(renderer, COLOR_BACKGROUND);
    (void)building_clock_draw_clear(renderer);
    draw_platforms(renderer, scene->world);
    for (uint8_t id = 0U; id < scene->state.worker_count; id++) {
        scene->state.workers[id].behavior_timer_ms = 4000U + ms;
        if (scene->state.workers[id].state == BUILDING_CLOCK_WORKER_DRINK) {
            scene->state.bottle_throws[id] = ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS
                                                 ? (building_clock_bottle_throw_t){0}
                                                 : (building_clock_bottle_throw_t){.elapsed_ms = BUILDING_CLOCK_BOTTLE_RELEASE_MS,
                                                                                   .origin = scene->state.workers[id].position,
                                                                                   .direction = scene->state.workers[id].facing == BUILDING_CLOCK_FACING_LEFT ? -1 : 1};
        }
        draw_worker(renderer, scene, id, false);
    }
    draw_bottle_throws(renderer, scene);
    building_clock_sdl_surface_present(renderer);
}

static uint32_t draw_and_hash(building_clock_surface_t* renderer, SDL_Surface* canvas, const building_clock_scene_snapshot_t* scene) {
    set_color(renderer, COLOR_BACKGROUND);
    (void)building_clock_draw_clear(renderer);
    draw_worker(renderer, scene, 0U, false);
    draw_bottle_throws(renderer, scene);
    building_clock_sdl_surface_present(renderer);
    uint32_t hash = UINT32_C(2166136261);
    for (int y = 0; y < canvas->h; y++) {
        const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
        for (int x = 0; x < canvas->w; x++)
            hash = (hash ^ row[x]) * UINT32_C(16777619);
    }
    return hash;
}

static void test_mixed_worker_designs(building_clock_surface_t* renderer, SDL_Surface* canvas, building_clock_scene_snapshot_t* scene) {
    const building_clock_scene_snapshot_t original = *scene;
    static const building_clock_worker_state_kind_t states[] = {BUILDING_CLOCK_WORKER_WALK, BUILDING_CLOCK_WORKER_CLIMB, BUILDING_CLOCK_WORKER_HAMMER, BUILDING_CLOCK_WORKER_DRINK,
                                                                BUILDING_CLOCK_WORKER_REST};
    const uint32_t flat_cap = SDL_MapRGBA(canvas->format, 178U, 91U, 92U, 255U);
    for (uint8_t id = 0U; id < scene->state.worker_count; id++) {
        for (unsigned state = 0U; state < sizeof(states) / sizeof(states[0]); state++) {
            for (unsigned facing = 0U; facing < 2U; facing++) {
                for (uint32_t ms = 0U; ms <= 1600U; ms += 800U) {
                    scene->state.workers[id].state = states[state];
                    scene->state.workers[id].facing = facing == 0U ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
                    scene->state.workers[id].behavior_timer_ms = 4000U + ms;
                    scene->state.elapsed_ms = ms;
                    scene->worker_presentation_positions[id] = (building_clock_point_t){240, 240};
                    const building_clock_scene_snapshot_t before = *scene;
                    set_color(renderer, COLOR_BACKGROUND);
                    (void)building_clock_draw_clear(renderer);
                    draw_worker(renderer, scene, id, false);
                    building_clock_sdl_surface_present(renderer);
                    unsigned cap_pixels = 0U;
                    for (int y = 210; y < 246; y++) {
                        const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
                        for (int x = 220; x < 260; x++)
                            cap_pixels += row[x] == flat_cap ? 1U : 0U;
                    }
                    assert((cap_pixels > 0U) == (id % 2U != 0U));
                    assert(memcmp(&before, scene, sizeof(*scene)) == 0);
                }
            }
        }
    }
    *scene = original;
    puts("Mixed crew: stable hard-hat/flat-cap assignment across jobs, facings and drinking tilt; read-only drawing");
}

static void test_timing_and_landings(const building_clock_world_t* world) {
    building_clock_worker_t first_break = {.behavior_timer_ms = 1000U};
    assert(break_elapsed_ms(&first_break) == 0U);
    first_break.behavior_timer_ms = 2500U;
    assert(break_elapsed_ms(&first_break) == 2000U);
    first_break.behavior_timer_ms = 3999U;
    assert(break_elapsed_ms(&first_break) > 3990U);
    first_break.behavior_timer_ms = 4000U;
    assert(break_elapsed_ms(&first_break) == 0U);
    const break_pose_t smoking_down = break_pose(BUILDING_CLOCK_WORKER_SMOKE, 0U);
    const break_pose_t smoking_up = break_pose(BUILDING_CLOCK_WORKER_SMOKE, 700U);
    const break_pose_t smoking_again = break_pose(BUILDING_CLOCK_WORKER_SMOKE, 2450U);
    assert(smoking_down.hand_y > smoking_up.hand_y && smoking_again.hand_y == smoking_up.hand_y);
    assert(break_pose(BUILDING_CLOCK_WORKER_DRINK, 1000U).hand_y < break_pose(BUILDING_CLOCK_WORKER_DRINK, 0U).hand_y);
    assert((BUILDING_CLOCK_BOTTLE_RELEASE_MS - BUILDING_CLOCK_BOTTLE_THROW_START_MS) * 2U == BUILDING_CLOCK_BOTTLE_THROW_START_MS - 1400U);
    assert(break_pose(BUILDING_CLOCK_WORKER_DRINK, BUILDING_CLOCK_BOTTLE_RELEASE_MS).hand_x == -4);
    assert(break_pose(BUILDING_CLOCK_WORKER_DRINK, BUILDING_CLOCK_BOTTLE_RELEASE_MS + 450U).hand_x == 6);
    const building_clock_point_t lowered_bottle = held_bottle_position(BUILDING_CLOCK_BOTTLE_THROW_START_MS);
    assert(lowered_bottle.x == 6 && lowered_bottle.y == -6);
    const building_clock_point_t released_bottle = held_bottle_position(BUILDING_CLOCK_BOTTLE_RELEASE_MS);
    const building_clock_point_t flying_bottle = tossed_bottle_position((building_clock_point_t){0, 0}, 1, 0U);
    assert(released_bottle.x == flying_bottle.x && released_bottle.y == flying_bottle.y);
    const bottle_landing_t upper = tossed_bottle_landing(world, (building_clock_point_t){165, 150}, 1);
    const bottle_landing_t lower = tossed_bottle_landing(world, (building_clock_point_t){414, 150}, -1);
    assert(upper.hit && upper.position.y == 147 && upper.elapsed_ms > 150U);
    assert(lower.hit && lower.position.y == 317 && lower.elapsed_ms > upper.elapsed_ms);
    assert(lower.elapsed_ms < 1400U);
    const building_clock_world_t empty = {0};
    assert(!tossed_bottle_landing(&empty, (building_clock_point_t){165, 150}, 1).hit);
    building_clock_world_t deep = {0};
    deep.platform_count = 1U;
    deep.platforms[0] = (building_clock_platform_t){.x_start = 0, .x_end = 479, .surface_y = 479};
    for (int direction = -1; direction <= 1; direction += 2) {
        const bottle_landing_t bottom = tossed_bottle_landing(&deep, (building_clock_point_t){240, 0}, direction);
        assert(bottom.hit && bottom.elapsed_ms > 1400U && bottom.elapsed_ms < BUILDING_CLOCK_BOTTLE_FLIGHT_MS);
        assert(tossed_bottle_position((building_clock_point_t){240, 0}, direction, BUILDING_CLOCK_BOTTLE_FLIGHT_MS).y > BUILDING_CLOCK_WORLD_HEIGHT);
    }
    for (unsigned style = 0U; style < 7U; style++) {
        const building_clock_point_t a = forward_bottle_position(BUILDING_CLOCK_BOTTLE_THROW_START_MS, style);
        const building_clock_point_t b = forward_bottle_position(BUILDING_CLOCK_BOTTLE_RELEASE_MS, style);
        const building_clock_point_t c = tossed_bottle_position((building_clock_point_t){0, 0}, -1, 0U);
        assert(a.x == 6 && a.y == -6 && b.x == c.x && b.y == c.y);
    }
    for (uint32_t ms = 0U; ms < 1400U; ms++) {
        const building_clock_point_t right = tossed_bottle_position((building_clock_point_t){240, 150}, 1, ms);
        const building_clock_point_t left = tossed_bottle_position((building_clock_point_t){240, 150}, -1, ms);
        assert(right.x + left.x == 480 && right.y == left.y);
        const building_clock_point_t next = tossed_bottle_position((building_clock_point_t){240, 150}, 1, ms + 1U);
        if (ms >= 150U)
            assert(next.y >= right.y);
    }
}

static void test_arm_reach_and_pouring(void) {
    for (unsigned activity = 0U; activity < 2U; activity++) {
        for (uint32_t ms = 0U; ms < 4000U; ms++) {
            const break_pose_t pose = break_pose(activity == 0U ? BUILDING_CLOCK_WORKER_SMOKE : BUILDING_CLOCK_WORKER_DRINK, ms);
            const int upper_x = pose.elbow_x - 2, upper_y = pose.elbow_y + 9;
            const int fore_x = pose.hand_x - pose.elbow_x, fore_y = pose.hand_y - pose.elbow_y;
            assert(upper_x * upper_x + upper_y * upper_y <= 36);
            assert(fore_x * fore_x + fore_y * fore_y <= 25);
            if (activity != 0U) {
                const break_pose_t forward = forward_throw_pose(ms);
                assert((forward.elbow_x - 2) * (forward.elbow_x - 2) + (forward.elbow_y + 9) * (forward.elbow_y + 9) <= 36);
                assert((forward.hand_x - forward.elbow_x) * (forward.hand_x - forward.elbow_x) + (forward.hand_y - forward.elbow_y) * (forward.hand_y - forward.elbow_y) <= 25);
            }
        }
    }
    assert(held_bottle_position(1000U).x - break_pose(BUILDING_CLOCK_WORKER_DRINK, 1000U).hand_x >= 6);
    for (uint32_t ms = 0U; ms < 360U; ms += 10U) {
        for (unsigned drop = 0U; drop < 4U; drop++) {
            const building_clock_point_t a = pouring_drop_position(ms, drop, 1);
            const building_clock_point_t b = pouring_drop_position(ms, drop, -1);
            assert(a.x == -b.x && a.y == b.y);
            assert(a.x >= 3 && a.x <= 10 && a.y >= -14 && a.y <= -11);
        }
    }
    const building_clock_point_t early = pouring_drop_position(0U, 0U, 1);
    const building_clock_point_t later = pouring_drop_position(250U, 0U, 1);
    assert(later.x < early.x && later.y > early.y);
}

static unsigned count_ink(SDL_Surface* canvas) {
    const uint32_t background = SDL_MapRGBA(canvas->format, COLOR_BACKGROUND.r, COLOR_BACKGROUND.g, COLOR_BACKGROUND.b, 255U);
    unsigned ink = 0U;
    for (int y = 0; y < canvas->h; y++) {
        const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
        for (int x = 0; x < canvas->w; x++)
            ink += row[x] != background ? 1U : 0U;
    }
    return ink;
}

static void test_bottle_and_smash(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    unsigned minimum = UINT_MAX, maximum = 0U;
    for (unsigned pose = 0U; pose < 8U; pose++) {
        for (int direction = -1; direction <= 1; direction += 2) {
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_bottle(renderer, 240, 240, pose, direction);
            building_clock_sdl_surface_present(renderer);
            const unsigned ink = count_ink(canvas);
            const uint32_t green = SDL_MapRGBA(canvas->format, COLOR_BOTTLE.r, COLOR_BOTTLE.g, COLOR_BOTTLE.b, 255U);
            const uint32_t blue = SDL_MapRGBA(canvas->format, COLOR_BOTTLE_LABEL.r, COLOR_BOTTLE_LABEL.g, COLOR_BOTTLE_LABEL.b, 255U);
            const uint32_t background = SDL_MapRGBA(canvas->format, COLOR_BACKGROUND.r, COLOR_BACKGROUND.g, COLOR_BACKGROUND.b, 255U);
            for (int y = 233; y <= 247; y++) {
                const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
                for (int x = 233; x <= 247; x++)
                    assert(row[x] == green || row[x] == blue || row[x] == background);
            }
            minimum = ink < minimum ? ink : minimum;
            maximum = ink > maximum ? ink : maximum;
        }
    }
    assert(minimum >= 20U && maximum - minimum <= 4U);
    const building_clock_platform_t platform = {.x_start = 0, .x_end = 479, .surface_y = 243};
    for (uint32_t age = 0U; age <= 750U; age += 50U) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_bottle_smash(renderer, (building_clock_point_t){240, 240}, &platform, 1, age);
        building_clock_sdl_surface_present(renderer);
        assert(age < 750U ? count_ink(canvas) == 5U : count_ink(canvas) == 0U);
        for (unsigned id = 0U; id < 5U; id++) {
            const building_clock_point_t start = rolling_bottle_fragment((building_clock_point_t){240, 240}, 1, 0U, id);
            const building_clock_point_t now = rolling_bottle_fragment((building_clock_point_t){240, 240}, 1, age, id);
            assert(now.x <= start.x && start.x - now.x <= 8 && now.y >= 241 && now.y <= 242);
            const building_clock_point_t mirrored = rolling_bottle_fragment((building_clock_point_t){240, 240}, -1, age, id);
            assert(mirrored.x + now.x == 480 && mirrored.y == now.y);
        }
    }
    printf("Bottle rotation footprint: %u..%u pixels; five rolling pixels for 750 ms\n", minimum, maximum);
}

static void test_render_replay(building_clock_surface_t* renderer, SDL_Surface* canvas, building_clock_scene_snapshot_t* scene) {
    for (unsigned state = 0U; state < 2U; state++) {
        building_clock_worker_t* worker = &scene->state.workers[0];
        worker->state = state == 0U ? BUILDING_CLOCK_WORKER_SMOKE : BUILDING_CLOCK_WORKER_DRINK;
        for (unsigned facing = 0U; facing < 2U; facing++) {
            worker->facing = facing == 0U ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
            uint32_t first_hash = 0U;
            unsigned changed = 0U;
            for (uint32_t ms = 0U; ms < 4000U; ms += 50U) {
                worker->behavior_timer_ms = 4000U + ms;
                const building_clock_scene_snapshot_t before = *scene;
                const uint32_t hash = draw_and_hash(renderer, canvas, scene);
                assert(memcmp(&before, scene, sizeof(before)) == 0);
                assert(hash == draw_and_hash(renderer, canvas, scene));
                worker->behavior_timer_ms += 4000U;
                assert(hash == draw_and_hash(renderer, canvas, scene));
                if (ms == 0U)
                    first_hash = hash;
                else if (hash != first_hash)
                    changed++;
            }
            assert(changed > 40U);
        }
    }
    /* Leaving the activity removes held props. Only an actual recorded release
     * may keep a bottle visible after the worker changes jobs. */
    building_clock_worker_t* worker = &scene->state.workers[0];
    worker->state = BUILDING_CLOCK_WORKER_INSPECT;
    worker->behavior_timer_ms = 0U;
    const uint32_t working = draw_and_hash(renderer, canvas, scene);
    for (uint32_t ms = 0U; ms < 4000U; ms += 50U) {
        worker->behavior_timer_ms = ms;
        assert(working == draw_and_hash(renderer, canvas, scene));
    }
    worker->state = BUILDING_CLOCK_WORKER_DRINK;
    worker->site_activity = BUILDING_CLOCK_UPKEEP_TEA;
    worker->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
    worker->site_elapsed_ms = 1000U;
    worker->behavior_timer_ms = 0U;
    const uint32_t tea = draw_and_hash(renderer, canvas, scene);
    worker->behavior_timer_ms = 3000U;
    assert(tea == draw_and_hash(renderer, canvas, scene));
}

static void test_real_throw_persists(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    for (unsigned rollover = 0U; rollover < 2U; rollover++) {
        viewer_t viewer = {.root_seed = DEFAULT_SEED, .generator_version = BUILDING_CLOCK_GENERATOR_VERSION, .scenario = SCENARIO_STABLE};
        assert(reset_viewer(&viewer, true));
        for (unsigned kind = 0U; kind < BUILDING_CLOCK_EVENT_COUNT; kind++)
            viewer.simulation.incidental_due_ms[kind] = UINT64_MAX;
        viewer.simulation.incident_policy.bottle_collisions = false;
        building_clock_worker_t* drinker = &viewer.simulation.state.workers[5];
        drinker->incidental_kind = BUILDING_CLOCK_EVENT_BOTTLE + 1U;
        drinker->incidental_elapsed_ms = 0U;
        drinker->behavior_timer_ms = 4000U;
        drinker->state = BUILDING_CLOCK_WORKER_DRINK;
        drinker->facing = BUILDING_CLOCK_FACING_RIGHT;
        drinker->throw_forward = false;
        for (unsigned step = 0U; step < 40U; step++)
            advance_viewer(&viewer, 50U);
        const building_clock_bottle_throw_t released = viewer.simulation.state.bottle_throws[5];
        const uint32_t expected_release = BUILDING_CLOCK_BOTTLE_RELEASE_MS;
        assert(released.direction == 1 && released.elapsed_ms == expected_release);
        building_clock_incidental_finish(&viewer.simulation, 5U, false);
        drinker->state = BUILDING_CLOCK_WORKER_WATCH;
        if (rollover != 0U)
            assert(building_clock_simulation_set_time(&viewer.simulation, &viewer.world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK);
        const bottle_landing_t landing = tossed_bottle_landing(&viewer.world, released.origin, released.direction);
        assert(landing.hit);
        /* The faster release may start the smash before this interruption.
         * Check every remaining sample, not an old minimum frame count. The
         * complete 750 ms smash is checked separately above. */
        unsigned expected_rolling_frames = 0U;
        for (unsigned step = 1U; step <= 20U; step++) {
            const uint64_t since_release = viewer.simulation.state.elapsed_ms + step * 50U - released.elapsed_ms;
            if (since_release >= landing.elapsed_ms && since_release < landing.elapsed_ms + 750U)
                expected_rolling_frames++;
        }
        unsigned rolling_frames = 0U;
        for (unsigned step = 0U; step < 20U; step++) {
            advance_viewer(&viewer, 50U);
            assert(memcmp(&released, &viewer.simulation.state.bottle_throws[5], sizeof(released)) == 0);
            assert(building_clock_scene_capture(&viewer.world, &viewer.simulation, &viewer.scene) == BUILDING_CLOCK_SCENE_OK);
            const uint64_t since_release = viewer.scene.state.elapsed_ms - released.elapsed_ms;
            if (since_release >= landing.elapsed_ms && since_release < landing.elapsed_ms + 750U) {
                set_color(renderer, COLOR_BACKGROUND);
                (void)building_clock_draw_clear(renderer);
                draw_bottle_throws(renderer, &viewer.scene);
                building_clock_sdl_surface_present(renderer);
                assert(count_ink(canvas) == 5U);
                rolling_frames++;
            }
        }
        assert(expected_rolling_frames > 0U && rolling_frames == expected_rolling_frames);
        /* Reset really clears release history, not merely the character pose. */
        assert(reset_viewer(&viewer, false));
        assert(viewer.simulation.state.bottle_throws[5].direction == 0);
        printf("Real interrupted break: %u visible ground-roll frames after %s\n", rolling_frames, rollover == 0U ? "worker resumed useful work" : "minute rollover");
    }
}

static void test_useful_work_interrupts(void) {
    building_clock_world_t world;
    const building_clock_world_selection_result_t selected = building_clock_select_world(&world, DEFAULT_SEED, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(selected.status == BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED);
    for (unsigned activity = 0U; activity < 2U; activity++) {
        for (uint32_t ms = 1000U; ms < 4000U; ms += 250U) {
            building_clock_simulation_t simulation;
            assert(building_clock_simulation_init(&simulation, &world, 1U) == BUILDING_CLOCK_SIMULATION_OK);
            assert(building_clock_simulation_set_time(&simulation, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
            building_clock_worker_t* worker = &simulation.state.workers[0];
            worker->state = activity == 0U ? BUILDING_CLOCK_WORKER_SMOKE : BUILDING_CLOCK_WORKER_DRINK;
            worker->behavior_timer_ms = ms;
            const building_clock_simple_job_spec_t job = {.kind = BUILDING_CLOCK_JOB_INSPECT, .target_node_id = worker->current_node_id, .action_duration_ms = 500U};
            uint8_t job_id;
            assert(building_clock_simulation_add_job(&simulation, &world, &job, &job_id) == BUILDING_CLOCK_SIMULATION_OK);
            for (unsigned step = 0U; step < 10U; step++)
                assert(building_clock_simulation_step(&simulation, &world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
            assert(simulation.state.jobs[job_id].status == BUILDING_CLOCK_JOB_COMPLETE);
            assert(worker->state != BUILDING_CLOCK_WORKER_SMOKE && worker->state != BUILDING_CLOCK_WORKER_DRINK);
        }
    }
}

static void test_wobble_expiry(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    building_clock_worker_t* w = &scene.state.workers[0];
    w->state = BUILDING_CLOCK_WORKER_WALK;
    scene.state.elapsed_ms = 9000U;
    w->drunk_until_ms = 9001U;
    const building_clock_scene_snapshot_t before = scene;
    const uint32_t drunken = draw_and_hash(renderer, canvas, &scene);
    assert(memcmp(&before, &scene, sizeof(scene)) == 0);
    w->drunk_until_ms = 0U;
    assert(drunken != draw_and_hash(renderer, canvas, &scene));
    w->drunk_until_ms = 9000U;
    const uint32_t expired = draw_and_hash(renderer, canvas, &scene);
    w->drunk_until_ms = 0U;
    assert(expired == draw_and_hash(renderer, canvas, &scene));
    w->state = BUILDING_CLOCK_WORKER_CLIMB;
    const uint32_t ladder = draw_and_hash(renderer, canvas, &scene);
    w->drunk_until_ms = 10000U;
    assert(ladder == draw_and_hash(renderer, canvas, &scene));
}

static void save_builder_design_sheets(const char* directory) {
    static const char* names[] = {"A CURRENT", "B STOCKY", "C LANKY", "D FLAT CAP", "E OLD HAND", "F GOGGLES"};
    static const struct {
        const char* label;
        building_clock_worker_state_kind_t state;
        building_clock_facing_t facing;
    } poses[] = {
        {"WALK RIGHT", BUILDING_CLOCK_WORKER_WALK, BUILDING_CLOCK_FACING_RIGHT},     {"WALK LEFT", BUILDING_CLOCK_WORKER_WALK, BUILDING_CLOCK_FACING_LEFT},
        {"CLIMB", BUILDING_CLOCK_WORKER_CLIMB, BUILDING_CLOCK_FACING_RIGHT},         {"HAMMER", BUILDING_CLOCK_WORKER_HAMMER, BUILDING_CLOCK_FACING_RIGHT},
        {"SHOVEL", BUILDING_CLOCK_WORKER_CLEAR_DEBRIS, BUILDING_CLOCK_FACING_RIGHT}, {"CARRY", BUILDING_CLOCK_WORKER_CARRY, BUILDING_CLOCK_FACING_RIGHT},
        {"SMOKE", BUILDING_CLOCK_WORKER_SMOKE, BUILDING_CLOCK_FACING_RIGHT},         {"DRINK / SIP", BUILDING_CLOCK_WORKER_DRINK, BUILDING_CLOCK_FACING_RIGHT},
        {"REST", BUILDING_CLOCK_WORKER_REST, BUILDING_CLOCK_FACING_RIGHT},
    };
    SDL_Surface* sheet = SDL_CreateRGBSurfaceWithFormat(0, 1360, 1232, 16, SDL_PIXELFORMAT_RGB565);
    assert(sheet != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(sheet);
    assert(renderer != NULL);
    building_clock_world_t world = {0};
    world.navigation.edge_count = 1U;
    building_clock_scene_snapshot_t scene = {.world = &world};
    scene.state.worker_count = 1U;
    for (unsigned frame = 0U; frame < 80U; frame++) {
        const uint32_t ms = frame * 50U;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 10, 1, COLOR_WORKER, "BUILDERS / ACTUAL GAME ANIMATION / A IS UNCHANGED REFERENCE");
        draw_text(renderer, 10, 26, 1, COLOR_WORKER, "EACH CELL: NATIVE SIZE AT LEFT + EXACT 4X PIXELS AT RIGHT");
        scene.state.elapsed_ms = ms;
        for (unsigned design = 0U; design < 6U; design++) {
            const int x = 144 + (int)design * 200;
            draw_text(renderer, x - 10, 50, 1, COLOR_WORKER, names[design]);
            for (unsigned p = 0U; p < sizeof(poses) / sizeof(poses[0]); p++) {
                const int y = 96 + (int)p * 128;
                if (design == 0U)
                    draw_text(renderer, 10, y + 12, 1, COLOR_WORKER, poses[p].label);
                const bool travelling = poses[p].state == BUILDING_CLOCK_WORKER_WALK || poses[p].state == BUILDING_CLOCK_WORKER_CLIMB || poses[p].state == BUILDING_CLOCK_WORKER_CARRY;
                scene.state.workers[0] = (building_clock_worker_t){.state = poses[p].state,
                                                                   .facing = poses[p].facing,
                                                                   .position = {(int16_t)(ms / 110U * 3U), 0},
                                                                   .reserved_edge_id = travelling ? 0U : BUILDING_CLOCK_INVALID_EDGE_ID,
                                                                   .current_job_id = BUILDING_CLOCK_INVALID_ID,
                                                                   .carried_load_id = poses[p].state == BUILDING_CLOCK_WORKER_CARRY ? 0U : BUILDING_CLOCK_INVALID_ID,
                                                                   .carried_debris_id = BUILDING_CLOCK_INVALID_ID,
                                                                   .tended_builder_id = BUILDING_CLOCK_INVALID_ID,
                                                                   .behavior_timer_ms = 4000U + (poses[p].state == BUILDING_CLOCK_WORKER_DRINK ? ms % BUILDING_CLOCK_BOTTLE_THROW_START_MS : ms),
                                                                   .state_elapsed_ms = ms};
                scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)(x + 16), (int16_t)(y + 40)};
                const building_clock_scene_snapshot_t before = scene;
                draw_worker_design(renderer, &scene, 0U, false, design);
                assert(memcmp(&before, &scene, sizeof(scene)) == 0);
                (void)building_clock_sdl_surface_scale(renderer, 4.0f, 4.0f);
                scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)((x + 116) / 4), (int16_t)((y + 96) / 4)};
                draw_worker_design(renderer, &scene, 0U, false, design);
                (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
            }
        }
        building_clock_sdl_surface_present(renderer);
        char path[512];
        const int length = snprintf(path, sizeof(path), "%s/builder_%02u.png", directory, frame);
        assert(length > 0 && (size_t)length < sizeof(path));
        assert(save_png(sheet, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(sheet);
    puts("Builder design contact sheets: 80 frames at 50 ms; six designs, nine actions; read-only drawing");
}

static void save_break_studies(const char* directory, bool balance_only) {
    static const char* throws[8] = {"A BACK / REF", "B FORWARD", "C COMPACT", "D DEEP BACK", "E HIGH FLICK", "F HIGH CLOSE", "G HIGH BACK", "H OVERHAND"};
    static const char* walks[8] = {"A INITIAL", "B SLOW SWAY", "C BIG SWAY", "D HEAD BOB", "E BALANCE", "F BIG SLOW", "G SLEEPY", "H QUICK ARMS"};
    static const char* balances[8] = {"A INITIAL", "B WINDMILL", "C SLOW REEL", "D KNEE DIP", "E ONE FOOT", "F CROUCH", "G WIDE ARMS", "H QUICK STEP"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1000, 1232, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world = {0};
    world.platform_count = 2U;
    world.platforms[0] = (building_clock_platform_t){.x_start = -100, .x_end = 100, .surface_y = 0};
    world.platforms[1] = (building_clock_platform_t){.x_start = -100, .x_end = 100, .surface_y = 38};
    building_clock_scene_snapshot_t scene = {.world = &world};
    scene.state.worker_count = 1U;
    for (unsigned kind = balance_only ? 2U : 0U; kind < (balance_only ? 3U : 2U); kind++) {
        for (unsigned frame = 0U; frame < (kind == 1U ? 100U : 80U); frame++) {
            const uint32_t ms = frame * 50U;
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_text(renderer, 10, 8, 1, COLOR_WORKER,
                      kind == 0U   ? "BOTTLE THROWS / ORIGINAL BACKWARD + SEVEN FORWARD GESTURES"
                      : kind == 1U ? "DRUNKEN WALK / INITIAL + SEVEN STUDIES / FEET STAY ON THE PLATFORM"
                                   : "BALANCE LOSS / A INITIAL + SEVEN STUDIES / STRUGGLE THEN RECOVER");
            draw_text(renderer, 10, 24, 1, COLOR_WORKER, "EIGHT ROWS / SEPARATE NATIVE AND EXACT 4X VIEWS / NO RESCALING OF THE ART");
            draw_text(renderer, 135, 44, 1, COLOR_WORKER, "RIGHT 1X");
            draw_text(renderer, 315, 44, 1, COLOR_WORKER, "RIGHT 4X");
            draw_text(renderer, 575, 44, 1, COLOR_WORKER, "LEFT 1X");
            draw_text(renderer, 755, 44, 1, COLOR_WORKER, "LEFT 4X");
            for (unsigned variant = 0U; variant < 8U; variant++) {
                const int row_top = 64 + (int)variant * 144;
                draw_text(renderer, 8, row_top + 64, 1, COLOR_WORKER, kind == 0U ? throws[variant] : kind == 1U ? walks[variant] : balances[variant]);
                for (unsigned facing_id = 0U; facing_id < 2U; facing_id++) {
                    for (unsigned size = 0U; size < 2U; size++) {
                        const int scale = size == 0U ? 1 : 4;
                        const int x = ((facing_id == 0U ? 0 : 440) + (size == 0U ? 160 : 360)) / scale;
                        const int y = (row_top + 116) / scale;
                        (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                        building_clock_worker_t* w = &scene.state.workers[0];
                        *w = (building_clock_worker_t){
                            .state = kind == 0U   ? BUILDING_CLOCK_WORKER_DRINK
                                     : kind == 1U ? BUILDING_CLOCK_WORKER_WALK
                                                  : BUILDING_CLOCK_WORKER_WATCH,
                            .facing = facing_id == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT,
                            .position = {(int16_t)(ms / BUILDING_CLOCK_WALK_MS_PER_UNIT), 0},
                            .current_job_id = BUILDING_CLOCK_INVALID_ID,
                            .reserved_edge_id = BUILDING_CLOCK_INVALID_EDGE_ID,
                            .carried_load_id = BUILDING_CLOCK_INVALID_ID,
                            .carried_debris_id = BUILDING_CLOCK_INVALID_ID,
                            .tended_builder_id = BUILDING_CLOCK_INVALID_ID,
                            .behavior_timer_ms = 4000U + ms,
                            .throw_forward = variant != 0U,
                            .drunk_until_ms = kind == 1U ? 10000U : 0U,
                            .balance = {.started_ms = 500U, .duration_ms = kind == 2U && ms >= 500U && ms < 3000U ? 2500U : 0U, .cause = BUILDING_CLOCK_BALANCE_STUMBLE, .direction = 1}};
                        scene.state.elapsed_ms = ms;
                        scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)x, (int16_t)y};
                        fill_rect(renderer, x - 24, y + 2, 48, 2, COLOR_STEEL_DARK);
                        draw_worker_study(renderer, &scene, 0U, false, 0U, variant == 0U ? 0U : variant - (kind == 0U ? 1U : 0U));
                        if (kind == 0U && ms >= BUILDING_CLOCK_BOTTLE_RELEASE_MS && ms < BUILDING_CLOCK_BOTTLE_RELEASE_MS + BUILDING_CLOCK_BOTTLE_FLIGHT_MS + 750U) {
                            const int facing = facing_id == 0U ? 1 : -1;
                            const int direction = facing * (variant == 0U ? 1 : -1);
                            const uint32_t age = ms - BUILDING_CLOCK_BOTTLE_RELEASE_MS;
                            const bottle_landing_t landing = tossed_bottle_landing(&world, (building_clock_point_t){0, 0}, direction);
                            if (age < landing.elapsed_ms) {
                                const building_clock_point_t p = tossed_bottle_position((building_clock_point_t){0, 0}, direction, age);
                                draw_bottle(renderer, x + p.x, y + p.y, age / 100U, direction);
                            } else if (landing.hit) {
                                building_clock_platform_t platform = world.platforms[landing.platform_id];
                                platform.x_start = (int16_t)(platform.x_start + x);
                                platform.x_end = (int16_t)(platform.x_end + x);
                                draw_bottle_smash(renderer, (building_clock_point_t){(int16_t)(x + landing.position.x), (int16_t)(y + landing.position.y)}, &platform, direction,
                                                  age - landing.elapsed_ms);
                            }
                        }
                        (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                    }
                }
            }
            building_clock_sdl_surface_present(renderer);
            char path[512];
            (void)snprintf(path, sizeof(path), "%s/%s_%03u.png", directory, kind == 0U ? "throw" : kind == 1U ? "wobble" : "balance", frame);
            assert(save_png(canvas, path));
        }
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
}

static void measure_natural_breaks(void) {
    const uint64_t seeds[] = {UINT64_C(0x2827ef2c6643fe98), UINT64_C(0x44b05394719c3d48), UINT64_C(0x6a09e667f3bcc909), UINT64_C(0x811f470770313572), UINT64_C(0xa678d9daf251c133)};
    for (unsigned root = 0U; root < 5U; root++) {
        viewer_t viewer = {.root_seed = seeds[root], .generator_version = BUILDING_CLOCK_GENERATOR_VERSION, .scenario = SCENARIO_STABLE};
        assert(reset_viewer(&viewer, true));
        uint64_t last[BUILDING_CLOCK_MAX_WORKERS] = {0};
        unsigned releases = 0U, forward = 0U, wobble_ticks = 0U;
        for (unsigned step = 0U; step < 3600U; step++) {
            advance_viewer(&viewer, 50U);
            for (uint8_t id = 0U; id < viewer.simulation.state.worker_count; id++) {
                const building_clock_worker_t* w = &viewer.simulation.state.workers[id];
                const building_clock_bottle_throw_t* b = &viewer.simulation.state.bottle_throws[id];
                if (b->direction != 0 && b->elapsed_ms != last[id]) {
                    last[id] = b->elapsed_ms;
                    releases++;
                    forward += w->throw_forward ? 1U : 0U;
                    printf("Bottle family=%u t=%" PRIu64 " worker=%u forward=%u origin=%d,%d\n", root, b->elapsed_ms, id, w->throw_forward, b->origin.x, b->origin.y);
                }
                wobble_ticks += w->state == BUILDING_CLOCK_WORKER_WALK && w->drunk_until_ms > viewer.simulation.state.elapsed_ms ? 1U : 0U;
            }
        }
        printf("Natural stable family=%u: 180 s, bottles=%u forward=%u drunken-walk worker-seconds=%.2f\n", root, releases, forward, wobble_ticks * 0.05);
    }
}

static void test_retaliation_blood_continuity(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    const uint16_t red = (uint16_t)SDL_MapRGBA(canvas->format, 229U, 36U, 51U, 255U);
    /* Immediately after the next hit, a droplet from the first burst is
     * still above the wound, and an older drip is nearing the platform. */
    for (unsigned facing = 0U; facing < 2U; facing++) {
        const int direction = facing == 0U ? -1 : 1;
        for (uint32_t elapsed = 600U; elapsed <= 601U; elapsed++) {
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            draw_retaliation_bleeding(renderer, 240, 240, direction, elapsed);
            building_clock_sdl_surface_present(renderer);
            const uint16_t* spray_row = (const uint16_t*)((const uint8_t*)canvas->pixels + 229 * canvas->pitch);
            const uint16_t* drip_row = (const uint16_t*)((const uint8_t*)canvas->pixels + 236 * canvas->pitch);
            assert(spray_row[240 + direction * 4 + 4] == red);
            assert(drip_row[240 + direction * 4 - 1] == red);
        }
    }
    unsigned previous_ink = 0U;
    for (uint32_t hit = 0U; hit < 5U; hit++) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_retaliation_bleeding(renderer, 240, 240, 1, hit * 600U + 150U);
        building_clock_sdl_surface_present(renderer);
        const unsigned ink = count_ink(canvas);
        assert(hit == 0U || (hit < 4U ? ink > previous_ink : ink >= previous_ink));
        previous_ink = ink;
    }
    puts("Blood continuity: earlier burst and stream survive the next strike in both facings");
}

static void test_retaliation_sinking(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    static building_clock_scene_snapshot_t scene;
    building_clock_world_t world;
    prepare_break_scene(&scene, &world);
    scene.state.retaliation = (building_clock_retaliation_t){.phase = BUILDING_CLOCK_RETALIATION_FALL, .attacker_id = 0U, .thrower_id = 1U, .repetitions = 7U};
    const uint16_t skin = (uint16_t)SDL_MapRGBA(canvas->format, COLOR_SKIN.r, COLOR_SKIN.g, COLOR_SKIN.b, COLOR_SKIN.a);
    for (unsigned facing = 0U; facing < 2U; facing++) {
        scene.state.workers[1].facing = facing == 0U ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
        int previous_top = 0;
        unsigned changes = 0U;
        for (uint32_t t = 0U; t <= 250U; t += 25U) {
            scene.state.retaliation.phase_elapsed_ms = t;
            const building_clock_scene_snapshot_t before = scene;
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            assert(draw_retaliation_pose(renderer, &scene, 1U, 240, 240, COLOR_STEEL, COLOR_WORKER, COLOR_SKIN, 0U));
            building_clock_sdl_surface_present(renderer);
            int top = canvas->h;
            for (int row = 210; row <= 240; row++) {
                const uint16_t* pixels = (const uint16_t*)((const uint8_t*)canvas->pixels + row * canvas->pitch);
                for (int column = 220; column <= 260; column++)
                    if (pixels[column] == skin && row < top)
                        top = row;
            }
            assert(top < canvas->h && top >= previous_top);
            changes += t != 0U && top != previous_top ? 1U : 0U;
            previous_top = top;
            assert(memcmp(&before, &scene, sizeof(scene)) == 0);
        }
        assert(changes >= 4U); /* Several descending poses, not one sprite swap. */
    }
    unsigned previous_ink = UINT_MAX;
    for (uint32_t t = 350U; t <= 750U; t += 50U) {
        scene.state.retaliation.phase_elapsed_ms = t;
        const building_clock_scene_snapshot_t before = scene;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        assert(draw_retaliation_pose(renderer, &scene, 1U, 240, 240, COLOR_STEEL, COLOR_WORKER, COLOR_SKIN, 0U));
        building_clock_sdl_surface_present(renderer);
        const unsigned ink = count_ink(canvas);
        assert(ink <= previous_ink && ink >= 50U);
        assert(memcmp(&before, &scene, sizeof(scene)) == 0);
        if (t == 750U)
            assert(ink == 50U); /* Only the fixed 25x2 pool remains. */
        previous_ink = ink;
    }
    scene.state.accident =
        (building_clock_accident_t){.phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH, .cause = BUILDING_CLOCK_DEATH_RETALIATION, .impact = {240, 240}, .impact_left = 200, .impact_right = 280};
    building_clock_point_t particle;
    for (uint32_t age = 0U; age < 900U; age += 50U) {
        scene.state.accident.elapsed_ms = age;
        for (unsigned id = 0U; id < BUILDING_CLOCK_ACCIDENT_PARTICLES; id++)
            assert(!building_clock_accident_particle(&scene.state.accident, id, age, &particle));
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_accident(renderer, &scene);
        building_clock_sdl_surface_present(renderer);
        assert(count_ink(canvas) == 50U);
    }
    scene.state.accident.cause = BUILDING_CLOCK_DEATH_FALL;
    assert(building_clock_accident_particle(&scene.state.accident, 0U, 0U, &particle));
    puts("Knife death: body sinks below a fixed pool, no impact fountain; fall splash retained");
}

static void test_retaliation_styles(building_clock_surface_t* renderer, SDL_Surface* canvas) {
    static building_clock_scene_snapshot_t scene;
    building_clock_world_t world;
    prepare_break_scene(&scene, &world);
    for (unsigned style = 0U; style < 2U; style++) {
        scene.state.retaliation = (building_clock_retaliation_t){.phase = BUILDING_CLOCK_RETALIATION_STRIKE, .attacker_id = 0U, .thrower_id = 1U, .repetitions = (uint8_t)(7U + style)};
        const unsigned selected = retaliation_attack_study(&scene.state.retaliation);
        assert(selected == (style == 0U ? 8U : 10U));
        for (uint32_t ms = 0U; ms < (7U + style) * BUILDING_CLOCK_RETALIATION_STRIKE_MS; ms += 50U) {
            scene.state.retaliation.phase_elapsed_ms = ms;
            assert(retaliation_attack_study(&scene.state.retaliation) == selected);
            const building_clock_scene_snapshot_t before = scene;
            const uint32_t hash = draw_and_hash(renderer, canvas, &scene);
            assert(hash == draw_and_hash(renderer, canvas, &scene));
            assert(memcmp(&before, &scene, sizeof(scene)) == 0);
        }
    }
    puts("Retaliation: one style per complete attack, deterministic/read-only live rendering");
}

static void save_retaliation_studies(const char* directory) {
    static const char* names[2] = {"A UP / SHORTER FOREARM", "C DOWN / ACCEPTED"};
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 1000, 368, 16, SDL_PIXELFORMAT_RGB565);
    assert(canvas != NULL);
    building_clock_surface_t* renderer = building_clock_sdl_surface_create(canvas);
    assert(renderer != NULL);
    building_clock_world_t world = {0};
    building_clock_scene_snapshot_t scene = {.world = &world};
    scene.state.worker_count = 2U;
    const uint32_t strikes_end = BUILDING_CLOCK_RETALIATION_ANGER_MS + 7U * 600U; /* Slower review, not live timing. */
    const uint32_t fall_end = strikes_end + BUILDING_CLOCK_RETALIATION_FALL_MS;
    for (unsigned frame = 0U; frame < 140U; frame++) {
        const uint32_t ms = frame * 50U;
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        draw_text(renderer, 10, 8, 1, COLOR_WORKER, "KNIFE DRAW + BENT-ELBOW UPWARD / HINGED DOWNWARD STRIKES / REVIEW TIMING ONLY");
        draw_text(renderer, 10, 26, 1, COLOR_WORKER, "NATIVE SIZE AT LEFT / EXACT 4X PIXELS AT RIGHT / ONE STYLE PER ATTACK");
        for (unsigned variant = 0U; variant < 2U; variant++) {
            const int baseline = 64 + (int)variant * 144 + 116;
            draw_text(renderer, 8, baseline - 54, 1, COLOR_WORKER, names[variant]);
            for (unsigned size = 0U; size < 2U; size++) {
                const int scale = size == 0U ? 1 : 4;
                const int ax = (size == 0U ? 230 : 550) / scale;
                const int y = baseline / scale;
                renderer->clip = (building_clock_draw_rect_t){size == 0U ? 200 : 480, baseline - 116, size == 0U ? 100 : 350, 140};
                (void)building_clock_sdl_surface_scale(renderer, (float)scale, (float)scale);
                fill_rect(renderer, ax - 14, y + 2, 54, 2, COLOR_STEEL_DARK);
                scene.state.elapsed_ms = ms;
                scene.state.retaliation = (building_clock_retaliation_t){.attacker_id = 0U,
                                                                         .thrower_id = 1U,
                                                                         .repetitions = 7U,
                                                                         .phase = ms < BUILDING_CLOCK_RETALIATION_ANGER_MS ? BUILDING_CLOCK_RETALIATION_ANGRY
                                                                                  : ms < strikes_end                       ? BUILDING_CLOCK_RETALIATION_STRIKE
                                                                                  : ms < fall_end                          ? BUILDING_CLOCK_RETALIATION_FALL
                                                                                                                           : BUILDING_CLOCK_RETALIATION_IDLE,
                                                                         .phase_elapsed_ms = ms < BUILDING_CLOCK_RETALIATION_ANGER_MS ? ms
                                                                                             : ms < strikes_end                       ? ms - BUILDING_CLOCK_RETALIATION_ANGER_MS
                                                                                                                                      : ms - strikes_end};
                for (uint8_t id = 0U; id < 2U; id++) {
                    scene.state.workers[id] = (building_clock_worker_t){.state = BUILDING_CLOCK_WORKER_WATCH,
                                                                        .facing = id == 0U ? BUILDING_CLOCK_FACING_RIGHT : BUILDING_CLOCK_FACING_LEFT,
                                                                        .current_job_id = BUILDING_CLOCK_INVALID_ID,
                                                                        .carried_load_id = BUILDING_CLOCK_INVALID_ID,
                                                                        .carried_debris_id = BUILDING_CLOCK_INVALID_ID,
                                                                        .reserved_edge_id = BUILDING_CLOCK_INVALID_EDGE_ID,
                                                                        .tended_builder_id = BUILDING_CLOCK_INVALID_ID};
                    scene.worker_presentation_positions[id] = (building_clock_point_t){(int16_t)(ax + id * 16), (int16_t)y};
                    if (ms >= fall_end && id == 1U)
                        continue;
                    if (!draw_retaliation_pose(renderer, &scene, id, ax + id * 16, y, (building_clock_draw_color_t){92, 104, 191, 255}, COLOR_WORKER, COLOR_SKIN, variant == 0U ? 8U : 10U))
                        draw_worker(renderer, &scene, id, false);
                }
                if (ms >= fall_end) {
                    scene.state.accident = (building_clock_accident_t){.phase = BUILDING_CLOCK_ACCIDENT_AFTERMATH,
                                                                       .cause = BUILDING_CLOCK_DEATH_RETALIATION,
                                                                       .elapsed_ms = ms - fall_end,
                                                                       .impact = {(int16_t)(ax + 16), (int16_t)y},
                                                                       .impact_left = (int16_t)(ax - 14),
                                                                       .impact_right = (int16_t)(ax + 40),
                                                                       .heaven = variant % 2U == 0U};
                    draw_accident(renderer, &scene);
                }
                (void)building_clock_sdl_surface_scale(renderer, 1.0f, 1.0f);
                renderer->clip = (building_clock_draw_rect_t){0, 0, canvas->w, canvas->h};
            }
        }
        building_clock_sdl_surface_present(renderer);
        char path[512];
        (void)snprintf(path, sizeof(path), "%s/retaliation_%03u.png", directory, frame);
        assert(save_png(canvas, path));
    }
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
}

static void test_retaliation_rollovers(void) {
    static viewer_t viewer;
    for (unsigned after_death = 0U; after_death < 2U; after_death++) {
        memset(&viewer, 0, sizeof(viewer));
        viewer.root_seed = DEFAULT_SEED;
        viewer.generator_version = BUILDING_CLOCK_GENERATOR_VERSION;
        viewer.scenario = SCENARIO_RETALIATION;
        assert(reset_viewer(&viewer, true));
        for (unsigned tries = 0U; tries < 600U; tries++) {
            assert(building_clock_simulation_step(&viewer.simulation, &viewer.world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
            if (after_death != 0U ? viewer.simulation.state.accident.deaths != 0U : viewer.simulation.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_STRIKE)
                break;
        }
        assert(after_death != 0U ? viewer.simulation.state.accident.deaths == 1U : viewer.simulation.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_STRIKE);
        /* Isolate this incident; the immediate-test scenario otherwise keeps
         * its 100% opportunity policy through the later quiet minute too. */
        viewer.simulation.incident_policy.retaliation_per_mille = 0U;
        assert(building_clock_simulation_set_time(&viewer.simulation, &viewer.world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK);
        for (unsigned quantum = 0U; quantum < 3600U; quantum++)
            assert(building_clock_simulation_step(&viewer.simulation, &viewer.world, 50U).status == BUILDING_CLOCK_SIMULATION_OK);
        assert(!building_clock_simulation_transition_active(&viewer.simulation));
        assert(viewer.simulation.state.retaliation.phase == BUILDING_CLOCK_RETALIATION_IDLE && viewer.simulation.metrics.evacuation_failures == 0U);
        /* These actors are on a roof outside the minute-units collapse area.
         * Unrelated rollover must no longer cancel their committed encounter. */
        assert(viewer.simulation.state.accident.deaths == 1U && viewer.simulation.state.accident.replacements == 1U);
        assert(viewer.simulation.state.retaliation.cancelled == 0U);
        for (uint8_t id = 0U; id < viewer.simulation.state.worker_count; id++)
            assert(viewer.simulation.state.workers[id].route_purpose != BUILDING_CLOCK_WORKER_ROUTE_RETALIATION);
    }
    puts("Generated-world unrelated rollovers during strikes and after death: encounter/replacement and reconstruction completed safely");
}

/* Movement/carrying studies share the accepted worker head and torso. */
static void worker_study_body(building_clock_surface_t* renderer, building_clock_scene_snapshot_t* scene, unsigned design, int x, int y);

#include "building_clock_carry_studies.inc"
#include "building_clock_climb_studies.inc"
#include "building_clock_hammer_studies.inc"
#include "building_clock_passing_studies.inc"
#include "building_clock_placement_studies.inc"
#include "building_clock_remaining_studies.inc"
#include "building_clock_rope_setup_studies.inc"
#include "building_clock_rope_travel_studies.inc"
#include "building_clock_sack_studies.inc"
#include "building_clock_selected_work_tests.inc"
#include "building_clock_tea_studies.inc"
#include "building_clock_tool_studies.inc"
#include "building_clock_wait_studies.inc"
#include "building_clock_walk_studies.inc"

int main(int argc, char** argv) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        return 1;
    if ((argc == 3 || argc == 4) && strcmp(argv[1], "--followup-studies") == 0) {
        const bool check = argc == 4 && strcmp(argv[3], "CHECK") == 0;
        const char* only = argc == 4 && !check ? argv[3] : NULL;
        if (only != NULL && find_followup_study(only) == NULL) {
            fprintf(stderr, "Follow-up ID must be E1, E2, M7, Q8, Q15 or W14\n");
            SDL_Quit();
            return 1;
        }
        const bool ok = save_remaining_studies(argv[2], only, check, false, true);
        SDL_Quit();
        return ok ? 0 : 1;
    }
    if ((argc == 3 || argc == 4) && strcmp(argv[1], "--selected-work-studies") == 0) {
        const bool ok = save_remaining_studies(argv[2], argc == 4 ? argv[3] : NULL, false, true, false);
        SDL_Quit();
        return ok ? 0 : 1;
    }
    if ((argc == 3 || argc == 4) && strcmp(argv[1], "--remaining-studies") == 0) {
        const bool check = argc == 4 && strcmp(argv[3], "CHECK") == 0;
        const bool ok = save_remaining_studies(argv[2], argc == 4 && !check ? argv[3] : NULL, check, false, false);
        SDL_Quit();
        return ok ? 0 : 1;
    }
    if (argc == 3 && (strcmp(argv[1], "--hammer-studies") == 0 || strcmp(argv[1], "--hammer-rebound-studies") == 0 || strcmp(argv[1], "--hammer-rebound-three-studies") == 0)) {
        save_hammer_studies(argv[2], strcmp(argv[1], "--hammer-rebound-three-studies") == 0 ? 3U : strcmp(argv[1], "--hammer-rebound-studies") == 0 ? 8U : 0U);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--placement-studies") == 0) {
        save_placement_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--rope-setup-studies") == 0) {
        save_rope_studies(argv[2], false);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--rope-travel-studies") == 0) {
        save_rope_studies(argv[2], true);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--wait-studies") == 0) {
        save_wait_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--tea-studies") == 0) {
        save_tea_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--tea-selected") == 0) {
        save_selected_tea(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--walk-studies") == 0) {
        save_walk_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--climb-studies") == 0) {
        save_climb_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--carry-studies") == 0) {
        save_carry_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--sack-studies") == 0) {
        save_sack_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--tool-studies") == 0) {
        save_tool_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    if (argc == 3 && strcmp(argv[1], "--passing-studies") == 0) {
        save_passing_studies(argv[2]);
        SDL_Quit();
        return 0;
    }
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, 480, 480, 16, SDL_PIXELFORMAT_RGB565);
    building_clock_surface_t* renderer = canvas == NULL ? NULL : building_clock_sdl_surface_create(canvas);
    if (renderer == NULL)
        return 1;
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    prepare_break_scene(&scene, &world);
    test_mixed_worker_designs(renderer, canvas, &scene);
    test_selected_tea(renderer, canvas);
    test_selected_climb(renderer, canvas);
    test_selected_carry(renderer, canvas);
    test_selected_sack(renderer, canvas);
    test_selected_tool(renderer, canvas);
    test_selected_passing(renderer, canvas);
    test_selected_wait(renderer, canvas);
    test_selected_rope_setup(renderer, canvas);
    test_selected_rope_travel(renderer, canvas);
    test_selected_work_gestures(renderer, canvas);
    test_selected_binoculars(renderer, canvas);
    test_selected_crane_sway(renderer, canvas);
    test_selected_crane_release(renderer, canvas);
    test_selected_mouse_and_sling(renderer, canvas);
    if (argc == 3 && strcmp(argv[1], "--builder-designs") == 0)
        save_builder_design_sheets(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--drinking-studies") == 0)
        save_break_studies(argv[2], false);
    if (argc == 3 && strcmp(argv[1], "--balance-studies") == 0)
        save_break_studies(argv[2], true);
    if (argc == 3 && strcmp(argv[1], "--retaliation-studies") == 0)
        save_retaliation_studies(argv[2]);
    if (argc == 2 && strcmp(argv[1], "--natural-breaks") == 0)
        measure_natural_breaks();
    test_timing_and_landings(&world);
    test_arm_reach_and_pouring();
    test_bottle_and_smash(renderer, canvas);
    test_render_replay(renderer, canvas, &scene);
    test_useful_work_interrupts();
    test_wobble_expiry(renderer, canvas);
    test_real_throw_persists(renderer, canvas);
    test_retaliation_rollovers();
    test_retaliation_styles(renderer, canvas);
    test_retaliation_blood_continuity(renderer, canvas);
    test_retaliation_sinking(renderer, canvas);
    puts("Break animation timing, landing, replay, read-only rendering and interruptions passed");
    prepare_break_scene(&scene, &world);
    const bool benchmark = argc == 2 && strcmp(argv[1], "--benchmark") == 0;
    if (argc == 2 && !benchmark && strcmp(argv[1], "--natural-breaks") != 0) {
        for (uint32_t ms = 0U; ms < 4000U; ms += 50U) {
            render_break_scene(renderer, &scene, ms);
            char path[1024];
            (void)snprintf(path, sizeof(path), "%s/%06u.png", argv[1], ms / 50U);
            if (!save_png(canvas, path))
                return 1;
        }
    }
    for (unsigned repeat = 0U; benchmark && repeat < 3U; repeat++) {
        const clock_t start = clock();
        for (uint32_t frame = 0U; frame < 20000U; frame++) {
            render_break_scene(renderer, &scene, (frame * 50U) % 4000U);
        }
        printf("Break rendering: four workers, repeat=%u, %.3f us/frame\n", repeat, (double)(clock() - start) * 1e6 / CLOCKS_PER_SEC / 20000.0);
    }
    for (unsigned pose = 0U; benchmark && pose < 4U; pose++) {
        prepare_break_scene(&scene, &world);
        for (uint8_t id = 0U; id < scene.state.worker_count; id++) {
            scene.state.workers[id].state = BUILDING_CLOCK_WORKER_WALK;
            scene.state.workers[id].drunk_until_ms = pose == 1U ? UINT64_MAX : 0U;
        }
        const clock_t start = clock();
        for (unsigned frame = 0U; frame < 50000U; frame++) {
            scene.state.elapsed_ms = frame * 30U;
            if (pose == 3U)
                scene.state.retaliation = (building_clock_retaliation_t){.phase = BUILDING_CLOCK_RETALIATION_STRIKE,
                                                                         .attacker_id = 0U,
                                                                         .thrower_id = 1U,
                                                                         .repetitions = 21U,
                                                                         .phase_elapsed_ms = frame * 30U % (21U * BUILDING_CLOCK_RETALIATION_STRIKE_MS)};
            for (uint8_t id = 0U; id < scene.state.worker_count; id++) {
                if (pose == 2U)
                    scene.state.workers[id].balance = (building_clock_balance_t){.started_ms = scene.state.elapsed_ms - frame % 80U * 30U, .duration_ms = 2500U, .direction = 1};
                draw_worker(renderer, &scene, id, false);
            }
        }
        printf("Four workers host draw CPU (%s): %.3f us/frame (no clear/presentation; not ESP32 timing)\n",
               pose == 3U   ? "retaliation"
               : pose == 2U ? "balancing"
               : pose == 1U ? "drunken"
                            : "sober",
               (double)(clock() - start) * 1e6 / CLOCKS_PER_SEC / 50000.0);
    }
    printf("Persistent sizes: worker=%zu state=%zu snapshot=%zu\n", sizeof(building_clock_worker_t), sizeof(building_clock_simulation_state_t), sizeof(building_clock_scene_snapshot_t));
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    SDL_Quit();
    return 0;
}
