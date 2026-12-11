#define SDL_MAIN_HANDLED
#include "../building_clock_art.inc"
#include "building_clock_sdl_surface.h"
#include <SDL2/SDL.h>

#include "building_clock_accidents.h"
#include "building_clock_animals.h"
#include "building_clock_generator.h"
#include "building_clock_geometry.h"
#include "building_clock_replay.h"
#include "building_clock_scene.h"
#include "building_clock_world_selection.h"
#include "glcdfont_5x7.h"

#include "building_clock_clock.h"
#include <inttypes.h>
#include <png.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define VIEW_SCALE 2
#define VIEW_STEP_MS 50U
#define DEFAULT_SEED UINT64_C(0x6a09e667f3bcc909)
#define NEXT_SEED_DELTA UINT64_C(0x9e3779b97f4a7c15)
#define DIAGNOSTIC_STAGE_COUNT 5U

typedef enum {
    SCENARIO_STABLE = 0,
    SCENARIO_SINGLE,
    SCENARIO_ROLLOVER,
    SCENARIO_MIDNIGHT,
    SCENARIO_UNFINISHED,
    SCENARIO_ANIMALS,
    SCENARIO_ACCIDENT,
    SCENARIO_RETALIATION,
    SCENARIO_COUNT,
} viewer_scenario_t;

typedef struct {
    uint64_t root_seed;
    uint32_t generator_version;
    viewer_scenario_t scenario;
    building_clock_world_t world;
    building_clock_world_selection_result_t selection;
    building_clock_simulation_t simulation;
    building_clock_clock_t clock;
    building_clock_scene_snapshot_t scene;
    building_clock_scene_snapshot_t previous_scene;
    bool interpolate;
    uint64_t presentation_elapsed_ms;
    building_clock_render_overlays_t overlays;
    bool paused;
    bool running;
    uint32_t speed;
    bool manual_crane;
    bool force_animals;
    bool bottle_test;
    bool balance_test;
    bool no_animals;
    bool no_accidents;
    bool live_clock;
    bool has_clock_start;
    bool no_preparation;
    bool trace_events;
    bool replay_checkpoints;
    building_clock_local_time_t clock_start;
    building_clock_afterlife_t afterlife;
    uint32_t interrupt_at_ms;
    bool interrupt_done;
    uint64_t next_job_refresh_ms;
} viewer_t;

static const char* topology_name(building_clock_topology_family_t topology) {
    switch (topology) {
    case BUILDING_CLOCK_TOPOLOGY_CONTINUOUS_LOWER_BRANCHES:
        return "CONTINUOUS LOWER";
    case BUILDING_CLOCK_TOPOLOGY_SPLIT_LOWER_RAISED_BRIDGE:
        return "SPLIT + BRIDGE";
    case BUILDING_CLOCK_TOPOLOGY_ASYMMETRIC_LOOP:
        return "ASYMMETRIC LOOP";
    case BUILDING_CLOCK_TOPOLOGY_TWIN_TOWERS:
        return "TWIN TOWERS";
    case BUILDING_CLOCK_TOPOLOGY_CENTRAL_ROUTE_MACHINERY:
        return "CENTRAL MACHINERY";
    default:
        return "UNKNOWN";
    }
}

static void draw_status(building_clock_surface_t* renderer, const viewer_t* viewer) {
    char line[160];
    fill_rect(renderer, 0, 0, BUILDING_CLOCK_WORLD_WIDTH, 25, (building_clock_draw_color_t){10, 12, 20, 255});
    (void)snprintf(line, sizeof(line), "SEED %016" PRIx64 "  V%" PRIu32 " A%u  %s  N%u E%u", viewer->world.replay.root_seed, viewer->world.replay.generator_version,
                   viewer->world.replay.generation_attempt, topology_name(viewer->world.topology_family), viewer->world.navigation.node_count, viewer->world.navigation.edge_count);
    draw_text(renderer, 4, 3, 1, COLOR_TEXT, line);
    (void)snprintf(line, sizeof(line), "%02u:%02u > %02u:%02u  %s  WAIT %" PRIu32 " CONFLICT %" PRIu32, viewer->scene.state.current_hour, viewer->scene.state.current_minute,
                   viewer->scene.state.target_hour, viewer->scene.state.target_minute, viewer->paused ? "PAUSED" : "RUN", viewer->scene.metrics.wait_events,
                   viewer->scene.metrics.reservation_conflicts);
    draw_text(renderer, 4, 13, 1, COLOR_TEXT, line);
}

static void render_scene(building_clock_surface_t* renderer, viewer_t* viewer) {
    if (building_clock_scene_capture(&viewer->world, &viewer->simulation, &viewer->scene) != BUILDING_CLOCK_SCENE_OK)
        return;
    if (viewer->interpolate) {
        building_clock_scene_snapshot_t presented;
        building_clock_scene_interpolate(&viewer->previous_scene, &viewer->scene, viewer->presentation_elapsed_ms, &presented);
        viewer->scene = presented;
    }
    building_clock_render(renderer, &viewer->scene, &viewer->overlays);
    if (viewer->overlays.status)
        draw_status(renderer, viewer);
}

static void refresh_demo_jobs(viewer_t* viewer) {
    if (building_clock_simulation_transition_active(&viewer->simulation)) {
        return;
    }
    for (uint8_t job = 0U; job < BUILDING_CLOCK_MAX_JOBS; job++) {
        const building_clock_job_status_t status = viewer->simulation.state.jobs[job].status;
        if (status == BUILDING_CLOCK_JOB_COMPLETE || status == BUILDING_CLOCK_JOB_CANCELLED) {
            (void)building_clock_simulation_recycle_job(&viewer->simulation, job);
        }
    }
}

static void scenario_times(viewer_scenario_t scenario, uint8_t* from_hour, uint8_t* from_minute, uint8_t* to_hour, uint8_t* to_minute) {
    *from_hour = 14U;
    *from_minute = 37U;
    *to_hour = 14U;
    *to_minute = 38U;
    if (scenario == SCENARIO_ROLLOVER) {
        *from_hour = 14U;
        *from_minute = 59U;
        *to_hour = 15U;
        *to_minute = 0U;
    } else if (scenario == SCENARIO_MIDNIGHT) {
        *from_hour = 23U;
        *from_minute = 59U;
        *to_hour = 0U;
        *to_minute = 0U;
    }
}

/* Dedicated accident fixtures start a free worker on a real elevated node.
 * This is initial test setup, not runtime teleportation or a death shortcut. */
static bool start_accident_fixture(viewer_t* viewer) {
    building_clock_worker_t* w = &viewer->simulation.state.workers[0];
    for (uint8_t node = 0U; node < viewer->world.navigation.node_count; node++) {
        const building_clock_point_t point = viewer->world.navigation.nodes[node].position;
        bool on_platform = false;
        for (uint8_t platform = 0U; platform < viewer->world.platform_count; platform++) {
            const building_clock_platform_t* p = &viewer->world.platforms[platform];
            on_platform |= point.y == p->surface_y && point.x >= p->x_start && point.x <= p->x_end;
        }
        if (!on_platform)
            continue;
        building_clock_navigation_release_owner(&viewer->simulation.navigation, 0U);
        w->position = viewer->world.navigation.nodes[node].position;
        w->current_node_id = node;
        if (building_clock_accidents_trigger(&viewer->simulation, &viewer->world, viewer->afterlife))
            return true;
    }
    return false;
}

/* A dedicated visual fixture begins at a real release, beside a colleague on
 * the same generated platform. Only initial setup changes positions. All hit
 * timing, balance and recovery afterwards come from the normal simulation. */
static bool start_bottle_fixture(viewer_t* viewer) {
    building_clock_simulation_t* s = &viewer->simulation;
    building_clock_worker_t* source = &s->state.workers[5];
    for (uint8_t id = 0U; id < viewer->world.platform_count; id++) {
        const building_clock_platform_t* platform = &viewer->world.platforms[id];
        if (source->position.y != platform->surface_y || source->position.x < platform->x_start || source->position.x > platform->x_end)
            continue;
        /* With the anatomical head hitbox, a 20-unit separation intersects
         * the real head arc; the old oversized hitbox also accepted 30. */
        const int direction = source->position.x - 20 >= platform->x_start + 8 ? 1 : -1;
        const int x = source->position.x - direction * 20;
        if (x < platform->x_start + 8 || x > platform->x_end - 8)
            continue;
        uint8_t node = BUILDING_CLOCK_INVALID_ID;
        for (uint8_t n = 0U; n < viewer->world.navigation.node_count; n++) {
            const building_clock_point_t p = viewer->world.navigation.nodes[n].position;
            if (p.y == platform->surface_y && p.x >= platform->x_start && p.x <= platform->x_end && building_clock_navigation_node_capacity(&viewer->world, n) >= BUILDING_CLOCK_MAX_WORKERS) {
                node = n;
                break;
            }
        }
        if (node == BUILDING_CLOCK_INVALID_ID)
            continue;
        building_clock_worker_t* target = &s->state.workers[0];
        building_clock_navigation_release_owner(&s->navigation, 0U);
        (void)building_clock_navigation_reserve_node(&viewer->world, &s->navigation, node, 0U);
        target->current_node_id = node;
        target->position = (building_clock_point_t){(int16_t)x, platform->surface_y};
        target->state = BUILDING_CLOCK_WORKER_INSPECT;
        target->site_activity = BUILDING_CLOCK_UPKEEP_SURVEY;
        target->site_phase = BUILDING_CLOCK_UPKEEP_WORK;
        target->site_station_id = id;
        target->site_partner_id = BUILDING_CLOCK_INVALID_ID;
        target->platform_activity_position = target->position;
        target->platform_activity_phase = BUILDING_CLOCK_PLATFORM_UPKEEP;
        source->state = BUILDING_CLOCK_WORKER_DRINK;
        source->behavior_timer_ms = 1000U + (BUILDING_CLOCK_BOTTLE_RELEASE_MS * 3U + 3U) / 4U;
        source->facing = direction > 0 ? BUILDING_CLOCK_FACING_LEFT : BUILDING_CLOCK_FACING_RIGHT;
        source->throw_forward = true;
        s->state.bottle_throws[5] = (building_clock_bottle_throw_t){.elapsed_ms = 0U, .origin = source->position, .direction = (int8_t)direction};
        printf("Bottle test starts at release: worker 5 -> worker 0, real platform %u at y=%d\n", id, platform->surface_y);
        return true;
    }
    return false;
}

static bool host_offset(time_t utc, int32_t* offset) {
    const struct tm* local = localtime(&utc);
    if (local == NULL)
        return false;
    const building_clock_local_time_t civil = {
        .date = {.year = (uint16_t)(local->tm_year + 1900), .month = (uint8_t)(local->tm_mon + 1), .day = (uint8_t)local->tm_mday},
        .hour = (uint8_t)local->tm_hour,
        .minute = (uint8_t)local->tm_min,
        .second = (uint8_t)local->tm_sec,
    };
    int64_t epoch;
    if (!building_clock_epoch_ms(&civil, 0, &epoch))
        return false;
    *offset = (int32_t)(epoch / 1000 - (int64_t)utc);
    return true;
}

static bool sample_live_clock(viewer_t* viewer, bool force) {
    struct timespec sample;
    int32_t offset;
    if (timespec_get(&sample, TIME_UTC) != TIME_UTC || !host_offset(sample.tv_sec, &offset))
        return false;
    const int64_t epoch = (int64_t)sample.tv_sec * 1000 + sample.tv_nsec / 1000000;
    const int64_t difference = epoch - viewer->clock.utc_ms;
    if (force || difference > 1000 || difference < -1000 || offset != viewer->clock.utc_offset_seconds) {
        if (building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, epoch, offset) != BUILDING_CLOCK_SIMULATION_OK)
            return false;
    }
    const int64_t boundary = (viewer->clock.utc_ms / 60000 + 1) * 60000;
    int32_t next_offset;
    if (host_offset((time_t)(boundary / 1000), &next_offset) && next_offset != viewer->clock.utc_offset_seconds)
        (void)building_clock_clock_schedule_offset(&viewer->clock, boundary, next_offset);
    return true;
}

static bool reset_viewer(viewer_t* viewer, bool select_world) {
    if (select_world) {
        viewer->selection = building_clock_select_world(&viewer->world, viewer->root_seed, viewer->generator_version);
        if (viewer->selection.status != BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED && viewer->selection.status != BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK) {
            fprintf(stderr, "World selection failed: %s\n", building_clock_world_selection_status_name(viewer->selection.status));
            return false;
        }
    }
    if (building_clock_simulation_init(&viewer->simulation, &viewer->world, 6U) != BUILDING_CLOCK_SIMULATION_OK) {
        return false;
    }
    viewer->simulation.crane_enabled = !viewer->manual_crane;
    viewer->simulation.animals_enabled = !viewer->no_animals;
    if (viewer->no_accidents)
        viewer->simulation.accident_interval_ms = 0U;
    viewer->interrupt_done = false;
    uint8_t from_hour;
    uint8_t from_minute;
    uint8_t to_hour;
    uint8_t to_minute;
    scenario_times(viewer->scenario, &from_hour, &from_minute, &to_hour, &to_minute);
    if (!viewer->live_clock && !viewer->has_clock_start && building_clock_simulation_set_time(&viewer->simulation, &viewer->world, from_hour, from_minute) != BUILDING_CLOCK_SIMULATION_OK) {
        return false;
    }
    viewer->simulation.state.date = (building_clock_date_t){.year = 1984U, .month = 10U, .day = 26U, .weekday = 5U};
    viewer->next_job_refresh_ms = viewer->scenario == SCENARIO_STABLE ? 5000U : 1000U;
    memset(&viewer->clock, 0, sizeof(viewer->clock));
    if (viewer->scenario == SCENARIO_UNFINISHED) {
        const building_clock_local_time_t initial =
            viewer->has_clock_start ? viewer->clock_start : (building_clock_local_time_t){.date = viewer->simulation.state.date, .hour = from_hour, .minute = from_minute};
        int64_t epoch;
        if (viewer->live_clock) {
            if (!sample_live_clock(viewer, true))
                return false;
        } else if (!building_clock_epoch_ms(&initial, 0, &epoch) || building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, epoch, 0) != BUILDING_CLOCK_SIMULATION_OK) {
            return false;
        }
        viewer->clock.preparation_enabled = !viewer->no_preparation;
    }
    if (viewer->scenario != SCENARIO_STABLE && viewer->scenario != SCENARIO_ANIMALS && viewer->scenario != SCENARIO_ACCIDENT && viewer->scenario != SCENARIO_RETALIATION &&
        viewer->scenario != SCENARIO_UNFINISHED && building_clock_simulation_set_time(&viewer->simulation, &viewer->world, to_hour, to_minute) != BUILDING_CLOCK_SIMULATION_OK) {
        return false;
    }
    if ((viewer->force_animals || viewer->scenario == SCENARIO_ANIMALS) && !building_clock_animals_trigger(&viewer->simulation, &viewer->world)) {
        fprintf(stderr, "Cannot start cat-and-mouse story in this world/state\n");
        return false;
    }
    if (viewer->scenario == SCENARIO_ACCIDENT && !start_accident_fixture(viewer)) {
        fprintf(stderr, "No safe accident fixture in this world\n");
        return false;
    }
    if ((viewer->bottle_test || viewer->scenario == SCENARIO_RETALIATION) && !start_bottle_fixture(viewer)) {
        fprintf(stderr, "No suitable generated platform for the bottle fixture\n");
        return false;
    }
    if (viewer->balance_test && !building_clock_balance_trigger(&viewer->simulation, &viewer->world, 5U, BUILDING_CLOCK_BALANCE_STUMBLE))
        return false;
    if (viewer->scenario == SCENARIO_RETALIATION) {
        building_clock_incident_policy_t p = viewer->simulation.incident_policy;
        p.retaliation_per_mille = 1000U;
        p.balance_interval_ms = 0U;
        p.bottle_edge_fall_per_mille = 0U;
        (void)building_clock_incidents_set_policy(&viewer->simulation, &p);
        viewer->simulation.accident_interval_ms = 0U;
    }
    printf("World seed=%016" PRIx64 " version=%" PRIu32 " attempt=%u topology=%s nodes=%u edges=%u%s\n", viewer->world.replay.root_seed, viewer->world.replay.generator_version,
           viewer->world.replay.generation_attempt, topology_name(viewer->world.topology_family), viewer->world.navigation.node_count, viewer->world.navigation.edge_count,
           viewer->selection.fallback_used ? " fallback" : "");
    if (viewer->scenario == SCENARIO_UNFINISHED) {
        building_clock_local_time_t now;
        if (building_clock_local_time(viewer->clock.utc_ms, viewer->clock.utc_offset_seconds, &now))
            printf("Clock: %s %04u-%02u-%02u %02u:%02u:%02u offset=%d seconds, advance preparation %s\n", viewer->live_clock ? "live" : "demo", now.date.year, now.date.month, now.date.day, now.hour,
                   now.minute, now.second, viewer->clock.utc_offset_seconds, viewer->clock.preparation_enabled ? "on" : "off");
    }
    if (viewer->replay_checkpoints)
        printf("Replay: world=%08" PRIx32 " initial=%08" PRIx32 "\n", building_clock_replay_world_hash(&viewer->world), building_clock_replay_state_hash(&viewer->simulation));
    return true;
}

static void advance_viewer(viewer_t* viewer, uint32_t elapsed_ms) {
    if (viewer->live_clock && !sample_live_clock(viewer, false)) {
        fprintf(stderr, "Cannot sample live clock\n");
        return;
    }
    uint32_t remaining = elapsed_ms;
    while (remaining > 0U) {
        uint32_t delta = remaining > BUILDING_CLOCK_SIMULATION_MAX_STEP_MS ? BUILDING_CLOCK_SIMULATION_MAX_STEP_MS : remaining;
        if (viewer->interpolate || viewer->replay_checkpoints) {
            if (delta > VIEW_STEP_MS)
                delta = VIEW_STEP_MS;
        }
        if (viewer->interpolate) {
            (void)building_clock_scene_capture(&viewer->world, &viewer->simulation, &viewer->previous_scene);
        }
        if (!viewer->interrupt_done && viewer->interrupt_at_ms > viewer->simulation.state.elapsed_ms && viewer->interrupt_at_ms - viewer->simulation.state.elapsed_ms < delta) {
            delta = (uint32_t)(viewer->interrupt_at_ms - viewer->simulation.state.elapsed_ms);
        }
        const uint8_t accident_phase = viewer->simulation.state.accident.phase;
        const uint8_t retaliation_phase = viewer->simulation.state.retaliation.phase;
        const uint32_t replacements = viewer->simulation.state.accident.replacements;
        const building_clock_balance_events_t incidents = viewer->simulation.state.balance_events;
        const uint32_t retaliation_started = viewer->simulation.state.retaliation.started;
        const building_clock_simulation_step_result_t result = viewer->scenario == SCENARIO_UNFINISHED ? building_clock_clock_step(&viewer->clock, &viewer->simulation, &viewer->world, delta)
                                                                                                       : building_clock_simulation_step(&viewer->simulation, &viewer->world, delta);
        if (viewer->scenario == SCENARIO_ACCIDENT && (accident_phase != viewer->simulation.state.accident.phase || replacements != viewer->simulation.state.accident.replacements)) {
            const building_clock_accident_t* a = &viewer->simulation.state.accident;
            printf("Accident: ms=%u phase=%u worker=%u at=%d,%d impact=%d,%d impact-ms=%u fall-ms=%u fate=%s replacements=%u\n", a->elapsed_ms, a->phase, a->worker_id,
                   viewer->simulation.state.workers[a->worker_id].position.x, viewer->simulation.state.workers[a->worker_id].position.y, a->impact.x, a->impact.y, a->impact_ms, a->fall_ms,
                   a->heaven ? "heaven" : "hell", a->replacements);
        }
        if ((viewer->bottle_test || viewer->balance_test) &&
            (incidents.started != viewer->simulation.state.balance_events.started || incidents.recovered != viewer->simulation.state.balance_events.recovered ||
             incidents.interrupted != viewer->simulation.state.balance_events.interrupted || incidents.falls != viewer->simulation.state.balance_events.falls ||
             incidents.bottle_hits != viewer->simulation.state.balance_events.bottle_hits)) {
            const building_clock_balance_events_t* e = &viewer->simulation.state.balance_events;
            printf("Balance: t=%" PRIu64 " started=%u recovered=%u interrupted=%u falls=%u hits=%u heads=%u\n", viewer->simulation.state.elapsed_ms, e->started, e->recovered, e->interrupted, e->falls,
                   e->bottle_hits, e->head_hits);
        }
        if (result.processed_ms == 0U) {
            break;
        }
        if (viewer->trace_events) {
            const building_clock_simulation_state_t* state = &viewer->simulation.state;
            const building_clock_retaliation_t* r = &state->retaliation;
            if (incidents.bottle_hits != state->balance_events.bottle_hits) {
                for (uint8_t owner = 0U; owner < state->worker_count; owner++) {
                    const building_clock_bottle_throw_t* b = &state->bottle_throws[owner];
                    if (b->hit_kind == BUILDING_CLOCK_BALANCE_NONE || b->elapsed_ms + b->hit_age_ms > state->elapsed_ms || state->elapsed_ms - b->elapsed_ms - b->hit_age_ms >= result.processed_ms)
                        continue;
                    printf("Hit: t=%" PRIu64 " owner=%u target=%u kind=%u accident=%u intent=%u recovery=%u fall-pending=%u at=%d,%d\n", state->elapsed_ms, owner, b->hit_worker_id, b->hit_kind,
                           state->accident.phase, r->started != retaliation_started, state->workers[b->hit_worker_id].balance.duration_ms, state->workers[b->hit_worker_id].balance.fall_pending,
                           b->hit_position.x, b->hit_position.y);
                }
            }
            if (retaliation_phase != r->phase || accident_phase != state->accident.phase || replacements != state->accident.replacements) {
                printf("Events: t=%" PRIu64 " retaliation=%u actors=%u->%u started=%u completed=%u cancelled=%u accident=%u deaths=%u replacements=%u\n", state->elapsed_ms, r->phase, r->attacker_id,
                       r->thrower_id, r->started, r->completed, r->cancelled, state->accident.phase, state->accident.deaths, state->accident.replacements);
                if (r->phase != BUILDING_CLOCK_RETALIATION_IDLE || retaliation_phase != BUILDING_CLOCK_RETALIATION_IDLE) {
                    const uint8_t actors[] = {r->attacker_id, r->thrower_id};
                    for (unsigned actor = 0U; actor < 2U; actor++) {
                        if (actors[actor] >= state->worker_count)
                            continue;
                        const building_clock_worker_t* w = &state->workers[actors[actor]];
                        printf("Actor: id=%u at=%d,%d presence=%u job=%u route=%u edge=%u rope=%u cargo=%u recovery=%u\n", actors[actor], w->position.x, w->position.y, w->presence, w->current_job_id,
                               w->route_purpose, w->reserved_edge_id, w->rope.phase, w->carried_load_id, w->balance.duration_ms);
                    }
                }
            }
        }
        remaining -= result.processed_ms;
        if (viewer->scenario == SCENARIO_RETALIATION && (retaliation_phase != viewer->simulation.state.retaliation.phase || replacements != viewer->simulation.state.accident.replacements)) {
            const building_clock_retaliation_t* r = &viewer->simulation.state.retaliation;
            printf("Retaliation: t=%" PRIu64 " phase=%u attacker=%u/%u thrower=%u/%u repetitions=%u completed=%u cancelled=%u deaths=%u replacements=%u\n", viewer->simulation.state.elapsed_ms,
                   r->phase, r->attacker_id, r->attacker_incarnation, r->thrower_id, r->thrower_incarnation, r->repetitions, r->completed, r->cancelled, viewer->simulation.state.accident.deaths,
                   viewer->simulation.state.accident.replacements);
        }
        const bool interrupt = viewer->interrupt_at_ms > 0U && !viewer->interrupt_done && viewer->simulation.state.elapsed_ms >= viewer->interrupt_at_ms;
        if (interrupt) {
            const uint16_t minutes = (uint16_t)(((uint16_t)viewer->simulation.state.target_hour * 60U + viewer->simulation.state.target_minute + 1U) % 1440U);
            if (viewer->scenario == SCENARIO_UNFINISHED)
                (void)building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, viewer->clock.utc_ms + 60000, viewer->clock.utc_offset_seconds);
            else
                (void)building_clock_simulation_set_time(&viewer->simulation, &viewer->world, (uint8_t)(minutes / 60U), (uint8_t)(minutes % 60U));
            viewer->interrupt_done = viewer->interrupt_done || interrupt;
        }
        if (viewer->simulation.state.elapsed_ms >= viewer->next_job_refresh_ms) {
            refresh_demo_jobs(viewer);
            viewer->next_job_refresh_ms = viewer->simulation.state.elapsed_ms + 1000U;
        }
        if (viewer->replay_checkpoints && viewer->simulation.state.elapsed_ms % 5000U == 0U)
            printf("Replay: ms=%" PRIu64 " state=%08" PRIx32 "\n", viewer->simulation.state.elapsed_ms, building_clock_replay_state_hash(&viewer->simulation));
    }
}

static bool save_png(SDL_Surface* surface, const char* path) {
    SDL_Surface* rgba = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0U);
    if (rgba == NULL) {
        return false;
    }
    FILE* file = fopen(path, "wb");
    if (file == NULL) {
        SDL_FreeSurface(rgba);
        return false;
    }
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png == NULL ? NULL : png_create_info_struct(png);
    if (png == NULL || info == NULL) {
        png_destroy_write_struct(&png, &info);
        (void)fclose(file);
        SDL_FreeSurface(rgba);
        return false;
    }
    if (setjmp(png_jmpbuf(png)) != 0) {
        png_destroy_write_struct(&png, &info);
        (void)fclose(file);
        SDL_FreeSurface(rgba);
        return false;
    }

    png_init_io(png, file);
    png_set_IHDR(png, info, (png_uint_32)rgba->w, (png_uint_32)rgba->h, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    for (int y = 0; y < rgba->h; y++) {
        png_write_row(png, (png_bytep)((uint8_t*)rgba->pixels + y * rgba->pitch));
    }
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    (void)fclose(file);
    SDL_FreeSurface(rgba);
    return true;
}

static bool path_is_png(const char* path) {
    const char* extension = strrchr(path, '.');
    return extension != NULL && strcmp(extension, ".png") == 0;
}

static void save_screenshot(SDL_Surface* surface, const char* path) {
    const bool saved = path_is_png(path) ? save_png(surface, path) : SDL_SaveBMP(surface, path) == 0;
    if (saved) {
        printf("Saved %s\n", path);
    } else {
        fprintf(stderr, "Unable to save %s\n", path);
    }
}

static void save_interactive_screenshot(SDL_Surface* surface) {
    char path[64];
    const time_t now = time(NULL);
    const struct tm* local = localtime(&now);
    if (local == NULL || strftime(path, sizeof(path), "building_clock_%Y%m%d_%H%M%S.png", local) == 0U) {
        (void)snprintf(path, sizeof(path), "building_clock.png");
    }
    save_screenshot(surface, path);
}

static void print_controls(void) {
    puts("Controls: SPACE pause | . / RIGHT step 50ms | R replay (demo) / resample (live) | N next seed");
    puts("          0 stable | 1 14:37->14:38 | 2 14:59->15:00 | 3 23:59->00:00");
    puts("          4 continuous: advance minute every 60 simulated seconds, even if unfinished | M next minute now");
    puts("          Continuous mode prepares from second 40; demolition waits for the minute boundary");
    puts("          C restart cat-and-mouse story now (no worker resources reserved)");
    puts("          A request a safe off-duty worker accident (refused during construction)");
    puts("          TAB status | V navigation | I node IDs | L locations | H hazards | W worker routes | D digit areas");
    puts("          S timestamped PNG screenshot | + / = / - speed (1x-8x) | ESC quit");
}

static void print_help(const char* program) {
    printf("Usage: %s [options]\n", program);
    puts("  --help, -h                 Show options and interactive controls; exit");
    puts("  --seed N                   Fixed root seed (decimal or 0x hexadecimal)");
    puts("  --scenario NAME            stable, single (default), rollover, midnight, continuous, animals, accident, retaliation");
    puts("                             unfinished is an alias for continuous (keyboard 4)");
    puts("  --afterlife NAME           auto (default), heaven or hell for accident tests");
    puts("  --no-accidents             Disable automatic fatal accidents (balance/hits and test trigger remain enabled)");
    puts("  --trace-events             Log actual bottle hits, retaliation phases, deaths and replacements (no behavior changes)");
    puts("  --replay-checkpoints       Read-only world/state fingerprints at exact five-second quanta for hardware comparison");
    puts("  --balance-test             Trigger worker 5 balance loss immediately (use --scenario stable)");
    puts("  --scenario retaliation     Real head-hit/recovery/retaliation/death/replacement test (test-only 100% opportunity)");
    puts("  --bottle-test              Initial real-platform bottle release beside a colleague; normal physics handles the hit");
    puts("  --no-crane                 Disable new crane dispatch for manual-only comparison");
    puts("  --live-clock               Continuous mode using host UTC and local calendar/timezone (not deterministic)");
    puts("  --clock-start DATE          Continuous demo start, e.g. 2026-12-31T23:59:35 (UTC)");
    puts("  --no-preparation            Continuous-mode A/B: disable minute-ahead staging/evacuation");
    puts("  --cat-mouse                Trigger one story immediately in any scenario/replay");
    puts("  --no-animals               Disable automatic incidental stories for comparisons");
    puts("  --animal-check             Render and check one complete cat-and-mouse story");
    puts("  --interrupt-at-ms N         Advance target once at N ms (multiple of 50)");
    puts("  --duration-ms N             Screenshot time or sequence duration in simulated ms");
    puts("  --screenshot FILE           Save a headless capture; .png selects PNG, otherwise BMP");
    puts("  --sequence DIR              Save numbered PNG frames to an existing directory");
    puts("                             animals sequences default to a complete story (240 s cap)");
    puts("                             accident sequences default to 22 simulated seconds");
    puts("                             retaliation sequences default to 30 simulated seconds");
    puts("  --sequence-start-ms N       Advance without rendering before capture (multiple of 50)");
    puts("  --frame-ms N                Sequence interval (default 100; positive multiple of 50)");
    puts("  --interpolate              Render between fixed 50 ms samples; permits any positive frame interval");
    puts("  --all-overlays              Start with all debug overlays enabled");
    puts("  --animation-check           Run character animation checks and exit");
    puts("  --animation-sheet PNG       Save animation sheet and run the checks");
    puts("  --diagnose N                Report generation/selection statistics for N roots");
    puts("");
    print_controls();
}

static void handle_key(viewer_t* viewer, SDL_Surface* surface, SDL_Keycode key) {
    switch (key) {
    case SDLK_TAB:
        viewer->overlays.status = !viewer->overlays.status;
        break;
    case SDLK_ESCAPE:
        viewer->running = false;
        break;
    case SDLK_SPACE:
        viewer->paused = !viewer->paused;
        break;
    case SDLK_PERIOD:
    case SDLK_RIGHT:
        advance_viewer(viewer, VIEW_STEP_MS);
        viewer->presentation_elapsed_ms = viewer->simulation.state.elapsed_ms;
        break;
    case SDLK_r:
        (void)reset_viewer(viewer, false);
        break;
    case SDLK_c:
        building_clock_animals_cancel(&viewer->simulation);
        if (!building_clock_animals_trigger(&viewer->simulation, &viewer->world))
            puts("Cat-and-mouse could not start: no free-handed worker on a suitable platform yet");
        break;
    case SDLK_a:
        if (!building_clock_accidents_trigger(&viewer->simulation, &viewer->world, viewer->afterlife))
            puts("No safe accident opportunity: worker busy, no clear fall, or story already active");
        break;
    case SDLK_n:
        viewer->root_seed += NEXT_SEED_DELTA;
        (void)reset_viewer(viewer, true);
        break;
    case SDLK_0:
    case SDLK_1:
    case SDLK_2:
    case SDLK_3:
    case SDLK_4:
        viewer->live_clock = false;
        viewer->has_clock_start = false;
        viewer->scenario = key == SDLK_4 ? SCENARIO_UNFINISHED : (key == SDLK_0 ? SCENARIO_STABLE : (key == SDLK_1 ? SCENARIO_SINGLE : (key == SDLK_2 ? SCENARIO_ROLLOVER : SCENARIO_MIDNIGHT)));
        (void)reset_viewer(viewer, false);
        break;
    case SDLK_v:
        viewer->overlays.navigation = !viewer->overlays.navigation;
        break;
    case SDLK_m: {
        const uint16_t minutes = (uint16_t)(((uint16_t)viewer->simulation.state.target_hour * 60U + viewer->simulation.state.target_minute + 1U) % 1440U);
        if (viewer->scenario == SCENARIO_UNFINISHED) {
            viewer->live_clock = false;
            (void)building_clock_clock_sync(&viewer->clock, &viewer->simulation, &viewer->world, viewer->clock.utc_ms + 60000, viewer->clock.utc_offset_seconds);
        } else {
            (void)building_clock_simulation_set_time(&viewer->simulation, &viewer->world, (uint8_t)(minutes / 60U), (uint8_t)(minutes % 60U));
        }
        break;
    }
    case SDLK_i:
        viewer->overlays.node_ids = !viewer->overlays.node_ids;
        viewer->overlays.navigation |= viewer->overlays.node_ids;
        break;
    case SDLK_l:
        viewer->overlays.locations = !viewer->overlays.locations;
        break;
    case SDLK_h:
        viewer->overlays.hazards = !viewer->overlays.hazards;
        break;
    case SDLK_w:
        viewer->overlays.worker_routes = !viewer->overlays.worker_routes;
        break;
    case SDLK_d:
        viewer->overlays.digit_areas = !viewer->overlays.digit_areas;
        break;
    case SDLK_s:
        save_interactive_screenshot(surface);
        break;
    case SDLK_PLUS:
    case SDLK_EQUALS:
    case SDLK_KP_PLUS:
        if (!viewer->live_clock && viewer->speed < 8U) {
            viewer->speed *= 2U;
        }
        break;
    case SDLK_MINUS:
    case SDLK_KP_MINUS:
        if (viewer->speed > 1U) {
            viewer->speed /= 2U;
        }
        break;
    default:
        break;
    }
}

typedef struct {
    uint32_t attempted[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint32_t stages[BUILDING_CLOCK_TOPOLOGY_COUNT][DIAGNOSTIC_STAGE_COUNT];
    uint32_t preliminary_reasons[BUILDING_CLOCK_TOPOLOGY_COUNT][BUILDING_CLOCK_PREVALIDATION_NEGATIVE_SPACE + 1U];
    uint32_t complete_reasons[BUILDING_CLOCK_TOPOLOGY_COUNT][BUILDING_CLOCK_COMPLETE_VALIDATION_DEBRIS_FOUNDATION_CONFLICT + 1U];
    uint32_t first_attempt[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint32_t accepted[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint64_t example_seed[BUILDING_CLOCK_TOPOLOGY_COUNT];
    uint32_t fallback_count;
    uint32_t hard_failure_count;
    uint32_t node_sum;
    uint8_t node_minimum;
    uint8_t node_maximum;
} topology_diagnostics_t;

static int run_diagnostics(uint32_t count) {
    topology_diagnostics_t diagnostics = {.node_minimum = UINT8_MAX};
    for (uint32_t index = 0U; index < count; index++) {
        const uint64_t seed = DEFAULT_SEED + NEXT_SEED_DELTA * index;
        building_clock_world_t candidate;
        building_clock_generate_candidate(&candidate, seed, BUILDING_CLOCK_GENERATOR_VERSION, 0U);
        diagnostics.first_attempt[candidate.topology_family]++;

        building_clock_world_t world;
        const building_clock_world_selection_result_t selection = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
        for (uint16_t record = 0U; record < selection.record_count; record++) {
            const building_clock_world_attempt_record_t* attempt = &selection.records[record];
            building_clock_generate_candidate(&candidate, attempt->root_seed, attempt->generator_version, attempt->attempt);
            const building_clock_topology_family_t family = candidate.topology_family;
            diagnostics.attempted[family]++;
            if ((unsigned int)attempt->stage < DIAGNOSTIC_STAGE_COUNT) {
                diagnostics.stages[family][attempt->stage]++;
            }
            if (attempt->stage == BUILDING_CLOCK_WORLD_ATTEMPT_PREVALIDATION_FAILED && attempt->prevalidation_reason <= BUILDING_CLOCK_PREVALIDATION_NEGATIVE_SPACE) {
                diagnostics.preliminary_reasons[family][attempt->prevalidation_reason]++;
            }
            if (attempt->stage == BUILDING_CLOCK_WORLD_ATTEMPT_COMPLETE_VALIDATION_FAILED && attempt->complete_validation_reason <= BUILDING_CLOCK_COMPLETE_VALIDATION_DEBRIS_FOUNDATION_CONFLICT) {
                diagnostics.complete_reasons[family][attempt->complete_validation_reason]++;
            }
        }
        if (selection.status == BUILDING_CLOCK_WORLD_SELECTION_HARD_FAILURE || selection.status == BUILDING_CLOCK_WORLD_SELECTION_INVALID_ARGUMENT) {
            diagnostics.hard_failure_count++;
            continue;
        }
        diagnostics.fallback_count += selection.fallback_used ? 1U : 0U;
        const building_clock_topology_family_t family = world.topology_family;
        if (diagnostics.accepted[family] == 0U) {
            diagnostics.example_seed[family] = seed;
        }
        diagnostics.accepted[family]++;
        diagnostics.node_sum += world.navigation.node_count;
        if (world.navigation.node_count < diagnostics.node_minimum) {
            diagnostics.node_minimum = world.navigation.node_count;
        }
        if (world.navigation.node_count > diagnostics.node_maximum) {
            diagnostics.node_maximum = world.navigation.node_count;
        }
    }

    printf("Topology diagnostics across %" PRIu32 " requested roots\n", count);
    puts("family                 first  attempts  prelim  nav  complete  accepted  final  example-seed");
    for (building_clock_topology_family_t family = 0; family < BUILDING_CLOCK_TOPOLOGY_COUNT; family++) {
        printf("%-22s %6" PRIu32 " %9" PRIu32 " %7" PRIu32 " %4" PRIu32 " %9" PRIu32 " %8" PRIu32 " %6" PRIu32 "  %016" PRIx64 "\n", topology_name(family), diagnostics.first_attempt[family],
               diagnostics.attempted[family], diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_PREVALIDATION_FAILED], diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_NAVIGATION_FAILED],
               diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_COMPLETE_VALIDATION_FAILED], diagnostics.stages[family][BUILDING_CLOCK_WORLD_ATTEMPT_ACCEPTED], diagnostics.accepted[family],
               diagnostics.example_seed[family]);
        for (building_clock_prevalidation_reason_t reason = BUILDING_CLOCK_PREVALIDATION_NULL_WORLD; reason <= BUILDING_CLOCK_PREVALIDATION_NEGATIVE_SPACE; reason++) {
            if (diagnostics.preliminary_reasons[family][reason] != 0U) {
                printf("  preliminary: %s (%" PRIu32 ")\n", building_clock_prevalidation_reason_name(reason), diagnostics.preliminary_reasons[family][reason]);
            }
        }
        for (building_clock_complete_validation_reason_t reason = BUILDING_CLOCK_COMPLETE_VALIDATION_NULL_WORLD; reason <= BUILDING_CLOCK_COMPLETE_VALIDATION_DEBRIS_FOUNDATION_CONFLICT; reason++) {
            if (diagnostics.complete_reasons[family][reason] != 0U) {
                printf("  complete: %s (%" PRIu32 ")\n", building_clock_complete_validation_reason_name(reason), diagnostics.complete_reasons[family][reason]);
            }
        }
    }
    const uint32_t accepted_count = count - diagnostics.hard_failure_count;
    printf("fallbacks=%" PRIu32 " hard-failures=%" PRIu32 " navigation-nodes min=%u max=%u average=%.2f\n", diagnostics.fallback_count, diagnostics.hard_failure_count, diagnostics.node_minimum,
           diagnostics.node_maximum, accepted_count == 0U ? 0.0 : (double)diagnostics.node_sum / accepted_count);
    return diagnostics.hard_failure_count == 0U ? 0 : 1;
}

static viewer_scenario_t parse_scenario(const char* name) {
    if (strcmp(name, "accident") == 0)
        return SCENARIO_ACCIDENT;
    if (strcmp(name, "retaliation") == 0)
        return SCENARIO_RETALIATION;
    if (strcmp(name, "animals") == 0)
        return SCENARIO_ANIMALS;
    if (strcmp(name, "unfinished") == 0 || strcmp(name, "continuous") == 0) {
        return SCENARIO_UNFINISHED;
    }
    if (strcmp(name, "stable") == 0) {
        return SCENARIO_STABLE;
    }
    if (strcmp(name, "rollover") == 0) {
        return SCENARIO_ROLLOVER;
    }
    if (strcmp(name, "midnight") == 0) {
        return SCENARIO_MIDNIGHT;
    }
    if (strcmp(name, "single") == 0) {
        return SCENARIO_SINGLE;
    }
    return SCENARIO_COUNT;
}

static bool check_character_animation(building_clock_surface_t* renderer, SDL_Surface* canvas, viewer_t* viewer, const char* sheet_path) {
    static const char* const names[] = {"IDLE",   "ASSIGN", "WALK",   "CLIMB",  "RIDE",   "CARRY", "PUSH",  "WAIT",  "TURN", "INSPECT",
                                        "HAMMER", "WINCH",  "SHOVEL", "DANGER", "UNPACK", "CHEER", "SMOKE", "DRINK", "REST", "WATCH"};
    if (building_clock_scene_capture(&viewer->world, &viewer->simulation, &viewer->scene) != BUILDING_CLOCK_SCENE_OK) {
        return false;
    }
    unsigned animated = 0U;
    for (unsigned state = 0U; state < sizeof(names) / sizeof(names[0]); state++) {
        uint32_t first = 0U;
        bool changed = false;
        for (unsigned frame = 0U; frame < 8U; frame++) {
            set_color(renderer, COLOR_BACKGROUND);
            (void)building_clock_draw_clear(renderer);
            building_clock_worker_t* worker = &viewer->scene.state.workers[0];
            *worker = (building_clock_worker_t){
                .state = (building_clock_worker_state_kind_t)state,
                .state_elapsed_ms = frame * 110U,
                .position = {(int16_t)(frame * 3U), 0},
                .facing = BUILDING_CLOCK_FACING_RIGHT,
                .reserved_edge_id = (state == BUILDING_CLOCK_WORKER_WALK || state == BUILDING_CLOCK_WORKER_CLIMB || state == BUILDING_CLOCK_WORKER_CARRY) ? 0U : BUILDING_CLOCK_INVALID_EDGE_ID,
                .current_job_id = state == BUILDING_CLOCK_WORKER_FINISH_JOB ? 0U : BUILDING_CLOCK_INVALID_ID,
                .tended_builder_id = state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY ? 1U : BUILDING_CLOCK_INVALID_ID,
                .carried_debris_id = BUILDING_CLOCK_INVALID_ID,
                .carried_load_id = state == BUILDING_CLOCK_WORKER_CARRY ? 0U : BUILDING_CLOCK_INVALID_ID};
            viewer->scene.state.workers[1].rope.moved_vertically = true;
            viewer->scene.state.jobs[0].kind = BUILDING_CLOCK_JOB_STAGE_MATERIAL;
            viewer->scene.state.elapsed_ms = frame * 110U;
            worker->behavior_timer_ms = frame * 500U;
            viewer->scene.worker_presentation_positions[0] = (building_clock_point_t){240, 240};
            draw_worker(renderer, &viewer->scene, 0U, false);
            building_clock_sdl_surface_present(renderer);
            uint32_t hash = UINT32_C(2166136261);
            for (int y = 205; y < 246; y++) {
                const uint16_t* row = (const uint16_t*)((const uint8_t*)canvas->pixels + y * canvas->pitch);
                for (int x = 215; x < 265; x++) {
                    hash = (hash ^ row[x]) * UINT32_C(16777619);
                }
            }
            if (frame == 0U)
                first = hash;
            changed |= hash != first;
        }
        animated += changed ? 1U : 0U;
        if ((state == BUILDING_CLOCK_WORKER_WALK || state == BUILDING_CLOCK_WORKER_CLIMB || state == BUILDING_CLOCK_WORKER_CARRY || state == BUILDING_CLOCK_WORKER_HAMMER ||
             state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY || state == BUILDING_CLOCK_WORKER_CLEAR_DEBRIS || state == BUILDING_CLOCK_WORKER_INSPECT || state == BUILDING_CLOCK_WORKER_FINISH_JOB ||
             state == BUILDING_CLOCK_WORKER_SMOKE || state == BUILDING_CLOCK_WORKER_DRINK) &&
            !changed) {
            fprintf(stderr, "No visible animation for %s\n", names[state]);
            return false;
        }
    }
    if (sheet_path != NULL) {
        set_color(renderer, COLOR_BACKGROUND);
        (void)building_clock_draw_clear(renderer);
        for (unsigned state = 0U; state < sizeof(names) / sizeof(names[0]); state++) {
            draw_text(renderer, 5, 5 + (int)state * 23, 1, COLOR_STEEL, names[state]);
            for (unsigned frame = 0U; frame < 8U; frame++) {
                building_clock_worker_t* worker = &viewer->scene.state.workers[0];
                worker->state = (building_clock_worker_state_kind_t)state;
                worker->reserved_edge_id = state == BUILDING_CLOCK_WORKER_CLIMB || state == BUILDING_CLOCK_WORKER_WALK ? 0U : BUILDING_CLOCK_INVALID_EDGE_ID;
                worker->position.x = (int16_t)(frame * 3U);
                worker->current_job_id = state == BUILDING_CLOCK_WORKER_FINISH_JOB ? 0U : BUILDING_CLOCK_INVALID_ID;
                worker->tended_builder_id = state == BUILDING_CLOCK_WORKER_OPERATE_MACHINERY ? 1U : BUILDING_CLOCK_INVALID_ID;
                worker->carried_load_id = state == BUILDING_CLOCK_WORKER_CARRY ? 0U : BUILDING_CLOCK_INVALID_ID;
                viewer->scene.state.elapsed_ms = frame * 110U;
                worker->behavior_timer_ms = frame * 500U;
                viewer->scene.worker_presentation_positions[0] = (building_clock_point_t){(int16_t)(135 + frame * 42U), (int16_t)(21 + state * 23U)};
                draw_worker(renderer, &viewer->scene, 0U, false);
            }
        }
        building_clock_sdl_surface_present(renderer);
        if (!save_png(canvas, sheet_path))
            return false;
    }
    printf("Character animation checks passed: %u changing poses\n", animated);
    return true;
}

static bool check_animal_story(building_clock_surface_t* renderer, viewer_t* viewer) {
    unsigned phases = 1U;
    while (viewer->simulation.state.animals.sequences_completed == 0U && viewer->simulation.state.elapsed_ms < 240000U) {
        const building_clock_animal_story_phase_t previous = viewer->simulation.state.animals.phase;
        const uint16_t mouse_jumps = viewer->simulation.state.animals.mouse_jumps, cat_jumps = viewer->simulation.state.animals.cat_jumps;
        advance_viewer(viewer, VIEW_STEP_MS);
        phases |= 1U << viewer->simulation.state.animals.phase;
        if (previous != viewer->simulation.state.animals.phase) {
            const building_clock_animal_story_t* s = &viewer->simulation.state.animals;
            printf("Animal phase: ms=%u phase=%u mouse=%d,%d cat=%d,%d\n", s->elapsed_ms, s->phase, s->mouse.position.x, s->mouse.position.y, s->cat.position.x, s->cat.position.y);
        }
        const building_clock_animal_story_t* s = &viewer->simulation.state.animals;
        if (mouse_jumps != s->mouse_jumps || cat_jumps != s->cat_jumps) {
            const bool mouse = mouse_jumps != s->mouse_jumps;
            const building_clock_animal_t* a = mouse ? &s->mouse : &s->cat;
            printf("Animal jump: ms=%u animal=%s at=%d,%d side=%d duration=%u\n", s->elapsed_ms, mouse ? "mouse" : "cat", a->position.x, a->position.y, a->jump_side, a->jump_duration_ms);
        }
        render_scene(renderer, viewer);
    }
    const building_clock_animal_story_t* story = &viewer->simulation.state.animals;
    if (phases != 4095U || story->sequences_completed != 1U || story->animals_exited != 2U || story->cheese_present || story->route_failures != 0U) {
        fprintf(stderr, "Incomplete animal story: phases=%u phase=%u completed=%u time=%u\n", phases, story->phase, story->sequences_completed, story->elapsed_ms);
        return false;
    }
    printf("Complete cat-and-mouse visual test: %u ms, %u route queries, %u ladder traversals\n", story->elapsed_ms, story->routes_planned, story->ladders_used);
    return true;
}

int main(int argc, char** argv) {
    viewer_t viewer = {
        .root_seed = DEFAULT_SEED,
        .generator_version = BUILDING_CLOCK_GENERATOR_VERSION,
        .scenario = SCENARIO_SINGLE,
        .paused = false,
        .running = true,
        .speed = 1U,
        .overlays = {0},
    };
    const char* screenshot_path = NULL;
    const char* sequence_directory = NULL;
    const char* animation_sheet = NULL;
    bool animation_check = false;
    bool animal_check = false;
    uint32_t frame_ms = 100U;
    uint32_t duration_ms = 0U;
    uint32_t sequence_start_ms = 0U;
    uint32_t diagnostic_count = 0U;
    for (int argument = 1; argument < argc; argument++) {
        if (strcmp(argv[argument], "--help") == 0 || strcmp(argv[argument], "-h") == 0) {
            print_help(argv[0]);
            return 0;
        } else if (strcmp(argv[argument], "--seed") == 0 && argument + 1 < argc) {
            viewer.root_seed = strtoull(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--scenario") == 0 && argument + 1 < argc) {
            viewer.scenario = parse_scenario(argv[++argument]);
            if (viewer.scenario == SCENARIO_COUNT) {
                fprintf(stderr, "Unknown scenario '%s'; use --help\n", argv[argument]);
                return 2;
            }
        } else if (strcmp(argv[argument], "--balance-test") == 0) {
            viewer.balance_test = true;
        } else if (strcmp(argv[argument], "--bottle-test") == 0) {
            viewer.bottle_test = true;
        } else if (strcmp(argv[argument], "--trace-events") == 0) {
            viewer.trace_events = true;
        } else if (strcmp(argv[argument], "--replay-checkpoints") == 0) {
            viewer.replay_checkpoints = true;
        } else if (strcmp(argv[argument], "--no-crane") == 0) {
            viewer.manual_crane = true;
        } else if (strcmp(argv[argument], "--live-clock") == 0) {
            viewer.live_clock = true;
            viewer.scenario = SCENARIO_UNFINISHED;
        } else if (strcmp(argv[argument], "--no-preparation") == 0) {
            viewer.no_preparation = true;
        } else if (strcmp(argv[argument], "--clock-start") == 0 && argument + 1 < argc) {
            unsigned year, month, day, hour, minute, second;
            char extra;
            if (sscanf(argv[++argument], "%4u-%2u-%2uT%2u:%2u:%2u%c", &year, &month, &day, &hour, &minute, &second, &extra) != 6) {
                fprintf(stderr, "Invalid clock start: use YYYY-MM-DDTHH:MM:SS\n");
                return 2;
            }
            viewer.clock_start = (building_clock_local_time_t){
                .date = {.year = (uint16_t)year, .month = (uint8_t)month, .day = (uint8_t)day}, .hour = (uint8_t)hour, .minute = (uint8_t)minute, .second = (uint8_t)second};
            int64_t epoch;
            if (!building_clock_epoch_ms(&viewer.clock_start, 0, &epoch)) {
                fprintf(stderr, "Clock start is not a valid Gregorian date/time\n");
                return 2;
            }
            viewer.has_clock_start = true;
        } else if (strcmp(argv[argument], "--cat-mouse") == 0) {
            viewer.force_animals = true;
        } else if (strcmp(argv[argument], "--no-animals") == 0) {
            viewer.no_animals = true;
        } else if (strcmp(argv[argument], "--no-accidents") == 0) {
            viewer.no_accidents = true;
        } else if (strcmp(argv[argument], "--afterlife") == 0 && argument + 1 < argc) {
            const char* name = argv[++argument];
            if (strcmp(name, "heaven") == 0)
                viewer.afterlife = BUILDING_CLOCK_AFTERLIFE_HEAVEN;
            else if (strcmp(name, "hell") == 0)
                viewer.afterlife = BUILDING_CLOCK_AFTERLIFE_HELL;
            else if (strcmp(name, "auto") != 0) {
                fprintf(stderr, "Unknown afterlife: %s\n", name);
                return 2;
            }
        } else if (strcmp(argv[argument], "--animal-check") == 0) {
            animal_check = true;
            viewer.scenario = SCENARIO_ANIMALS;
            viewer.force_animals = true;
        } else if (strcmp(argv[argument], "--interrupt-at-ms") == 0 && argument + 1 < argc) {
            viewer.interrupt_at_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
            if (viewer.interrupt_at_ms % VIEW_STEP_MS != 0U) {
                fprintf(stderr, "Interruption time must be a multiple of 50 ms\n");
                return 2;
            }
        } else if (strcmp(argv[argument], "--screenshot") == 0 && argument + 1 < argc) {
            screenshot_path = argv[++argument];
        } else if (strcmp(argv[argument], "--sequence") == 0 && argument + 1 < argc) {
            sequence_directory = argv[++argument];
        } else if (strcmp(argv[argument], "--sequence-start-ms") == 0 && argument + 1 < argc) {
            sequence_start_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--frame-ms") == 0 && argument + 1 < argc) {
            frame_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--interpolate") == 0) {
            viewer.interpolate = true;
        } else if (strcmp(argv[argument], "--animation-check") == 0) {
            animation_check = true;
        } else if (strcmp(argv[argument], "--animation-sheet") == 0 && argument + 1 < argc) {
            animation_check = true;
            animation_sheet = argv[++argument];
        } else if (strcmp(argv[argument], "--duration-ms") == 0 && argument + 1 < argc) {
            duration_ms = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--diagnose") == 0 && argument + 1 < argc) {
            diagnostic_count = (uint32_t)strtoul(argv[++argument], NULL, 0);
        } else if (strcmp(argv[argument], "--all-overlays") == 0) {
            viewer.overlays = (building_clock_render_overlays_t){true, true, true, true, true, true, true};
        } else {
            fprintf(stderr, "Unknown option or missing argument: %s; use --help\n", argv[argument]);
            return 2;
        }
    }
    if (diagnostic_count > 0U) {
        return run_diagnostics(diagnostic_count);
    }
    if (viewer.live_clock || viewer.has_clock_start)
        viewer.scenario = SCENARIO_UNFINISHED;
    if (viewer.live_clock && viewer.has_clock_start) {
        fprintf(stderr, "Choose --live-clock or --clock-start, not both\n");
        return 2;
    }
    if (viewer.no_animals && (viewer.force_animals || viewer.scenario == SCENARIO_ANIMALS)) {
        fprintf(stderr, "--no-animals cannot be combined with an immediate animal story\n");
        return 2;
    }
    if (viewer.scenario == SCENARIO_ANIMALS && sequence_directory != NULL && duration_ms == 0U)
        duration_ms = 240000U;
    if (viewer.scenario == SCENARIO_ACCIDENT && sequence_directory != NULL && duration_ms == 0U)
        duration_ms = 22000U;
    if (viewer.scenario == SCENARIO_RETALIATION && sequence_directory != NULL && duration_ms == 0U)
        duration_ms = 30000U;
    if (!reset_viewer(&viewer, true)) {
        return 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Surface* canvas = SDL_CreateRGBSurfaceWithFormat(0, BUILDING_CLOCK_WORLD_WIDTH, BUILDING_CLOCK_WORLD_HEIGHT, 16, SDL_PIXELFORMAT_RGB565);
    building_clock_surface_t* renderer = canvas == NULL ? NULL : building_clock_sdl_surface_create(canvas);
    if (canvas == NULL || renderer == NULL) {
        fprintf(stderr, "Unable to create software canvas: %s\n", SDL_GetError());
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 1;
    }
    if (sequence_start_ms != 0U && (sequence_directory == NULL || sequence_start_ms % VIEW_STEP_MS != 0U)) {
        fprintf(stderr, "Sequence start requires --sequence and a multiple of 50 ms\n");
        building_clock_sdl_surface_destroy(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 2;
    }
    if (animation_check || animal_check || sequence_directory != NULL) {
        bool success = true;
        if (animal_check) {
            success = check_animal_story(renderer, &viewer);
        } else if (animation_check) {
            success = check_character_animation(renderer, canvas, &viewer, animation_sheet);
        } else if (frame_ms == 0U || (!viewer.interpolate && frame_ms % VIEW_STEP_MS != 0U)) {
            fprintf(stderr, "Sequence interval must be positive%s\n", viewer.interpolate ? "" : " and a multiple of 50 ms");
            success = false;
        } else {
            advance_viewer(&viewer, sequence_start_ms);
            printf("Sequence starts at simulation ms=%" PRIu64 "\n", viewer.simulation.state.elapsed_ms);
            uint32_t elapsed = 0U;
            unsigned frame = 0U;
            for (;;) {
                viewer.presentation_elapsed_ms = (uint64_t)sequence_start_ms + elapsed;
                render_scene(renderer, &viewer);
                char path[1024];
                const int length = snprintf(path, sizeof(path), "%s/%06u.png", sequence_directory, frame++);
                if (length < 0 || (size_t)length >= sizeof(path) || !save_png(canvas, path)) {
                    success = false;
                    break;
                }
                if (elapsed == duration_ms || (viewer.scenario == SCENARIO_ANIMALS && viewer.simulation.state.animals.sequences_completed != 0U))
                    break;
                const uint32_t delta = duration_ms - elapsed < frame_ms ? duration_ms - elapsed : frame_ms;
                if (viewer.interpolate) {
                    const uint64_t target = (uint64_t)sequence_start_ms + elapsed + delta;
                    while (viewer.simulation.state.elapsed_ms < target)
                        advance_viewer(&viewer, VIEW_STEP_MS);
                } else {
                    advance_viewer(&viewer, delta);
                }
                elapsed += delta;
            }
        }
        building_clock_sdl_surface_destroy(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return success ? 0 : 1;
    }
    if (screenshot_path != NULL) {
        advance_viewer(&viewer, duration_ms);
        viewer.presentation_elapsed_ms = viewer.simulation.state.elapsed_ms;
        render_scene(renderer, &viewer);
        save_screenshot(canvas, screenshot_path);
        building_clock_sdl_surface_destroy(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 0;
    }

    SDL_Window* window = SDL_CreateWindow("Building Clock semantic viewer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, BUILDING_CLOCK_WORLD_WIDTH * VIEW_SCALE,
                                          BUILDING_CLOCK_WORLD_HEIGHT * VIEW_SCALE, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (window == NULL) {
        fprintf(stderr, "Unable to create window: %s\n", SDL_GetError());
        building_clock_sdl_surface_destroy(renderer);
        SDL_FreeSurface(canvas);
        SDL_Quit();
        return 1;
    }
    print_controls();
    viewer.interpolate = true;
    uint32_t previous_ticks = SDL_GetTicks();
    uint32_t accumulated_ms = 0U;
    while (viewer.running) {
        SDL_Event event;
        while (SDL_PollEvent(&event) != 0) {
            if (event.type == SDL_QUIT) {
                viewer.running = false;
            } else if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
                handle_key(&viewer, canvas, event.key.keysym.sym);
            }
        }
        const uint32_t now = SDL_GetTicks();
        const uint32_t frame_ms = now - previous_ticks;
        previous_ticks = now;
        if (!viewer.paused) {
            accumulated_ms += frame_ms * viewer.speed;
            while (accumulated_ms >= VIEW_STEP_MS) {
                advance_viewer(&viewer, VIEW_STEP_MS);
                accumulated_ms -= VIEW_STEP_MS;
            }
        }
        if (!viewer.paused)
            viewer.presentation_elapsed_ms =
                viewer.simulation.state.elapsed_ms >= VIEW_STEP_MS ? viewer.simulation.state.elapsed_ms - VIEW_STEP_MS + accumulated_ms : viewer.simulation.state.elapsed_ms;
        render_scene(renderer, &viewer);
        SDL_Surface* window_surface = SDL_GetWindowSurface(window);
        if (window_surface != NULL) {
            (void)SDL_BlitScaled(canvas, NULL, window_surface, NULL);
            (void)SDL_UpdateWindowSurface(window);
        }
        SDL_Delay(10U);
    }
    SDL_DestroyWindow(window);
    building_clock_sdl_surface_destroy(renderer);
    SDL_FreeSurface(canvas);
    SDL_Quit();
    return 0;
}
