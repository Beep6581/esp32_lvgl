#include "building_clock_app.h"

#include "board.h"
#include "building_clock_clock.h"
#include "building_clock_generator.h"
#include "building_clock_render.h"
#include "building_clock_replay.h"
#include "building_clock_seed.h"
#include "building_clock_world_selection.h"
#include "display.h"
#include "sdkconfig.h"

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

#include "esp_attr.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define BUILDERS_STACK_BYTES 8192U
#define BUILDERS_LOG_STACK_BYTES 4096U
#define BUILDERS_LOG_PERIOD_US INT64_C(5000000)
#define BUILDERS_FRAME_TIMEOUT_MS 250U

typedef struct {
    uint64_t steps, total_us;
    uint32_t worst_us, window_worst_us, backlog_ms, worst_backlog_ms, late_steps, errors;
} simulation_metrics_t;

typedef struct {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
    building_clock_scene_snapshot_t samples[2];
} builders_external_t;

typedef struct {
    uint64_t elapsed_us, frames, attempts, unique, render_us, capture_us, wait_us;
    uint64_t dirty_tiles, copied_tiles, interval_total, steps, simulation_us;
    uint32_t render_max, capture_max, wait_max, late_frames, max_dirty, max_commands, fallbacks;
    uint32_t intervals, interval_min, interval_max, interval_bins[6];
    simulation_metrics_t simulation;
    uint32_t internal_free, largest_free, psram_free, simulation_stack, render_stack;
    int64_t utc_ms;
    int32_t utc_offset;
    uint64_t site_ms;
    uint32_t completed, route_failures;
    uint64_t root_seed;
    uint64_t replay_ms;
    uint32_t replay_hash;
    uint32_t deaths, retaliation_started, retaliation_completed, retaliation_cancelled;
    uint8_t retaliation_phase, attacker, target;
    uint8_t workers, jobs, loads, current_hour, current_minute, target_hour, target_minute, phases[4], falling, debris;
} builders_log_record_t;

typedef struct {
    builders_external_t* external;
    building_clock_simulation_t simulation;
    building_clock_clock_t clock;
    SemaphoreHandle_t mutex;
    TaskHandle_t simulation_task, render_task, log_task;
    QueueHandle_t log_queue;
    esp_lcd_panel_handle_t panel;
    uint16_t* buffers[2];
    building_clock_render_cache_t* render_cache;
    volatile uint32_t completions;
    uint32_t safe_completion;
    unsigned back;
    bool pending;
    bool wall_time_valid;
    unsigned sample_index;
    simulation_metrics_t metrics;
    int64_t started_us;
    uint64_t replay_ms;
    uint32_t replay_hash;
} builders_app_t;

/* Kept off both task stacks. Only the selected app mode compiles this BSS.
 * One simulation owner; one renderer owns its copied scene and both buffers. */
static builders_app_t s_app;
static const char* TAG = "builders";

/* UART writes can block for tens of milliseconds. Only this low-priority task
 * formats/emits periodic diagnostics; a full queue drops a report, never a frame. */
static void log_task(void* argument) {
    builders_app_t* app = argument;
    builders_log_record_t r;
    for (;;) {
        if (xQueueReceive(app->log_queue, &r, portMAX_DELAY) != pdTRUE)
            continue;
        ESP_LOGI(TAG, "damage: commands-max=%" PRIu32 " tiles(mean/max)=%" PRIu64 "/%" PRIu32 " copied-mean=%" PRIu64 " fallbacks=%" PRIu32 " unchanged=%" PRIu64, r.max_commands,
                 r.dirty_tiles / r.attempts, r.max_dirty, r.copied_tiles / r.attempts, r.fallbacks, r.attempts - r.frames);
        ESP_LOGI(TAG,
                 "pacing: intervals=%" PRIu32 " us(min/mean/max)=%" PRIu32 "/%" PRIu64 "/%" PRIu32 " bins(<20/25/30/40/60/>=60ms)=%" PRIu32 "/%" PRIu32 "/%" PRIu32 "/%" PRIu32 "/%" PRIu32 "/%" PRIu32,
                 r.intervals, r.intervals == 0 ? 0 : r.interval_min, r.intervals == 0 ? 0 : r.interval_total / r.intervals, r.interval_max, r.interval_bins[0], r.interval_bins[1], r.interval_bins[2],
                 r.interval_bins[3], r.interval_bins[4], r.interval_bins[5]);
        ESP_LOGI(TAG,
                 "dirty RGB565: submit=%" PRIu64 ".%01" PRIu64 " FPS unique=%" PRIu64 " frames/%" PRIu64 "ms render=%" PRIu64 "/%" PRIu32 "us capture+lock=%" PRIu64 "/%" PRIu32 "us wait=%" PRIu64
                 "/%" PRIu32 "us late=%" PRIu32,
                 r.frames * 1000000 / r.elapsed_us, r.frames * 10000000 / r.elapsed_us % 10, r.unique, r.elapsed_us / 1000, r.render_us / r.attempts, r.render_max, r.capture_us / r.attempts,
                 r.capture_max, r.wait_us / r.attempts, r.wait_max, r.late_frames);
        ESP_LOGI(TAG,
                 "sim: steps=%" PRIu64 " mean=%" PRIu64 "us window-max=%" PRIu32 "us worst-ever=%" PRIu32 "us backlog=%" PRIu32 "/%" PRIu32 "ms late-passes=%" PRIu32 " errors=%" PRIu32
                 " | internal=%u largest=%u psram=%u stacks(sim/render)=%u/%u B | workers=%u jobs=%u loads=%u log-stack=%u B",
                 r.steps, r.steps == 0 ? 0 : r.simulation_us / r.steps, r.simulation.window_worst_us, r.simulation.worst_us, r.simulation.backlog_ms, r.simulation.worst_backlog_ms,
                 r.simulation.late_steps, r.simulation.errors, (unsigned)r.internal_free, (unsigned)r.largest_free, (unsigned)r.psram_free, (unsigned)r.simulation_stack, (unsigned)r.render_stack,
                 r.workers, r.jobs, r.loads, (unsigned)uxTaskGetStackHighWaterMark(NULL));
        building_clock_local_time_t civil;
        if (building_clock_local_time(r.utc_ms, r.utc_offset, &civil))
            ESP_LOGI(TAG, "site: ms=%" PRIu64 " clock=%02u:%02u:%02u current=%02u:%02u target=%02u:%02u phases=%u/%u/%u/%u falling=%u debris=%u completed=%" PRIu32 " routes-failed=%" PRIu32,
                     r.site_ms, civil.hour, civil.minute, civil.second, r.current_hour, r.current_minute, r.target_hour, r.target_minute, r.phases[0], r.phases[1], r.phases[2], r.phases[3], r.falling,
                     r.debris, r.completed, r.route_failures);
        ESP_LOGI(TAG, "events: seed=%016" PRIx64 " deaths=%" PRIu32 " retaliation(started/completed/cancelled)=%" PRIu32 "/%" PRIu32 "/%" PRIu32 " phase=%u actors=%u->%u", r.root_seed, r.deaths,
                 r.retaliation_started, r.retaliation_completed, r.retaliation_cancelled, r.retaliation_phase, r.attacker, r.target);
        ESP_LOGI(TAG, "replay: ms=%" PRIu64 " state=%08" PRIx32, r.replay_ms, r.replay_hash);
    }
}

static bool IRAM_ATTR frame_complete(esp_lcd_panel_handle_t panel, const esp_lcd_rgb_panel_event_data_t* event, void* context) {
    (void)panel;
    (void)event;
    builders_app_t* app = context;
    app->completions++;
    BaseType_t woken = pdFALSE;
    if (app->render_task != NULL)
        vTaskNotifyGiveFromISR(app->render_task, &woken);
    return woken == pdTRUE;
}

/* Exactly the direct Flame Clock's conservative reuse fence: a completion
 * AFTER the post-submit count makes the old front safe. VSYNC/draw-complete
 * are not substitutes, particularly with bounce-buffer prefetch. */
static esp_err_t wait_for_back_buffer(builders_app_t* app) {
    if (!app->pending)
        return ESP_OK;
    while ((int32_t)(app->completions - app->safe_completion) < 0) {
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(BUILDERS_FRAME_TIMEOUT_MS)) == 0U)
            return ESP_ERR_TIMEOUT;
    }
    app->back ^= 1U;
    app->pending = false;
    return ESP_OK;
}

static esp_err_t submit_frame(builders_app_t* app) {
    (void)ulTaskNotifyTake(pdTRUE, 0);
    const esp_err_t err = esp_lcd_panel_draw_bitmap(app->panel, 0, 0, BOARD_LCD_HRES, BOARD_LCD_VRES, app->buffers[app->back]);
    if (err == ESP_OK) {
        app->safe_completion = app->completions + 1U;
        app->pending = true;
    }
    return err;
}

static bool local_offset(time_t utc, int32_t* offset) {
    struct tm tm;
    if (localtime_r(&utc, &tm) == NULL || tm.tm_year + 1900 < 2020 || tm.tm_year + 1900 > 9999)
        return false;
    const building_clock_local_time_t local = {
        .date = {.year = (uint16_t)(tm.tm_year + 1900), .month = (uint8_t)(tm.tm_mon + 1), .day = (uint8_t)tm.tm_mday},
        .hour = (uint8_t)tm.tm_hour,
        .minute = (uint8_t)tm.tm_min,
        .second = (uint8_t)tm.tm_sec,
    };
    int64_t as_utc;
    if (!building_clock_epoch_ms(&local, 0, &as_utc))
        return false;
    const int64_t delta = as_utc / 1000 - (int64_t)utc;
    if (delta < -64800 || delta > 64800 || delta % 60 != 0)
        return false;
    *offset = (int32_t)delta;
    return true;
}

/* Called by the simulation owner, never the renderer. Existing system time
 * and timezone are inputs; this app does not start Wi-Fi, SNTP or an RTC. */
static void synchronize_wall_time(builders_app_t* app) {
#if CONFIG_BUILDERS_DEMO_CLOCK
    /* Explicit profiling input, not a rendering-dependent simulation speed. */
    (void)app;
    return;
#endif
    struct timeval now;
    int32_t offset;
    if (gettimeofday(&now, NULL) != 0 || !local_offset(now.tv_sec, &offset))
        return;
    const int64_t utc_ms = (int64_t)now.tv_sec * 1000 + now.tv_usec / 1000;
    const int64_t drift = utc_ms - app->clock.utc_ms;
    if (!app->wall_time_valid || drift > 1000 || drift < -1000 || offset != app->clock.utc_offset_seconds) {
        if (building_clock_clock_sync(&app->clock, &app->simulation, &app->external->world, utc_ms, offset) != BUILDING_CLOCK_SIMULATION_OK) {
            app->metrics.errors++;
            return;
        }
        if (!app->wall_time_valid)
            ESP_LOGI(TAG, "using system UTC/local timezone");
        app->wall_time_valid = true;
    }
    const int64_t boundary = (app->clock.utc_ms / 60000 + 1) * 60000;
    int32_t next_offset;
    if (local_offset((time_t)(boundary / 1000), &next_offset) && next_offset != app->clock.utc_offset_seconds)
        (void)building_clock_clock_schedule_offset(&app->clock, boundary, next_offset);
}

static void simulation_task(void* argument) {
    builders_app_t* app = argument;
    int64_t previous_us = app->started_us;
    uint64_t backlog_us = 0;
    uint64_t next_recycle_ms = 1000;
    int64_t next_wall_sample_us = previous_us + 1000000;
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        const int64_t now = esp_timer_get_time();
        backlog_us += (uint64_t)(now - previous_us);
        previous_us = now;
        xSemaphoreTake(app->mutex, portMAX_DELAY);
        /* Don't confuse ordinary render lag with a wall-clock discontinuity.
         * Drain retained simulation time first; then sample the wall clock. */
        unsigned processed_ms = 0;
        while (backlog_us >= 50000U && processed_ms < BUILDING_CLOCK_SIMULATION_MAX_STEP_MS) {
            const int64_t start = esp_timer_get_time();
            const building_clock_simulation_step_result_t result = building_clock_clock_step(&app->clock, &app->simulation, &app->external->world, 50U);
            const uint32_t cost = (uint32_t)(esp_timer_get_time() - start);
            app->metrics.steps++;
            app->metrics.total_us += cost;
            if (cost > app->metrics.worst_us)
                app->metrics.worst_us = cost;
            if (cost > app->metrics.window_worst_us)
                app->metrics.window_worst_us = cost;
            if (result.processed_ms == 0U || result.status > BUILDING_CLOCK_SIMULATION_DELTA_CLAMPED) {
                app->metrics.errors++;
                break;
            }
            backlog_us -= (uint64_t)result.processed_ms * 1000U;
            processed_ms += result.processed_ms;
            if (app->simulation.state.elapsed_ms >= next_recycle_ms) {
                /* Same terminal-job housekeeping as the desktop viewer. */
                if (!building_clock_simulation_transition_active(&app->simulation)) {
                    for (uint8_t job = 0; job < BUILDING_CLOCK_MAX_JOBS; job++) {
                        const building_clock_job_status_t status = app->simulation.state.jobs[job].status;
                        if (status == BUILDING_CLOCK_JOB_COMPLETE || status == BUILDING_CLOCK_JOB_CANCELLED)
                            (void)building_clock_simulation_recycle_job(&app->simulation, job);
                    }
                }
                next_recycle_ms = app->simulation.state.elapsed_ms + 1000U;
            }
            if (app->simulation.state.elapsed_ms % 5000U == 0U) {
                app->replay_ms = app->simulation.state.elapsed_ms;
                app->replay_hash = building_clock_replay_state_hash(&app->simulation);
            }
            const unsigned next_sample = app->sample_index ^ 1U;
            if (building_clock_scene_capture(&app->external->world, &app->simulation, &app->external->samples[next_sample]) == BUILDING_CLOCK_SCENE_OK)
                app->sample_index = next_sample;
            else
                app->metrics.errors++;
        }
        app->metrics.backlog_ms = (uint32_t)(backlog_us / 1000U > UINT32_MAX ? UINT32_MAX : backlog_us / 1000U);
        if (app->metrics.backlog_ms > app->metrics.worst_backlog_ms)
            app->metrics.worst_backlog_ms = app->metrics.backlog_ms;
        if (backlog_us >= 50000U)
            app->metrics.late_steps++;
        if (now >= next_wall_sample_us && backlog_us < 50000U) {
            synchronize_wall_time(app);
            next_wall_sample_us = now + 1000000;
        }
        xSemaphoreGive(app->mutex);
        /* Bounded work per pass, no elapsed time discarded, no render wait. */
        xTaskDelayUntil(&wake, pdMS_TO_TICKS(50));
    }
}

static void render_task(void* argument) {
    builders_app_t* app = argument;
    app->render_task = xTaskGetCurrentTaskHandle();
    TickType_t wake = xTaskGetTickCount();
    int64_t window_start = esp_timer_get_time();
    uint64_t frames = 0, attempts = 0, unique = 0, render_us = 0, capture_us = 0, wait_us = 0, previous_elapsed = UINT64_MAX;
    uint64_t dirty_tiles = 0, copied_tiles = 0;
    uint32_t max_dirty = 0, max_commands = 0, fallbacks = 0;
    int64_t last_submit_us = 0;
    uint64_t interval_total = 0;
    uint32_t intervals = 0, interval_min = UINT32_MAX, interval_max = 0, interval_bins[6] = {0};
    uint32_t render_max = 0, capture_max = 0, wait_max = 0, late_frames = 0;
    simulation_metrics_t previous_metrics = {0};
    for (;;) {
        const int64_t frame_start = esp_timer_get_time();
        ESP_ERROR_CHECK(wait_for_back_buffer(app));
        const uint32_t waiting = (uint32_t)(esp_timer_get_time() - frame_start);
        const bool log_due = esp_timer_get_time() - window_start >= BUILDERS_LOG_PERIOD_US;
        const int64_t capture_start = esp_timer_get_time();
        xSemaphoreTake(app->mutex, portMAX_DELAY);
        /* One quantum of presentation delay provides known endpoints rather
         * than predicting movement through a reservation or phase boundary. */
        const uint64_t wall_elapsed_ms = (uint64_t)(esp_timer_get_time() - app->started_us) / 1000U;
        const uint64_t presentation_ms = wall_elapsed_ms > BUILDING_CLOCK_SIMULATION_QUANTUM_MS ? wall_elapsed_ms - BUILDING_CLOCK_SIMULATION_QUANTUM_MS : 0U;
        building_clock_scene_interpolate(&app->external->samples[app->sample_index ^ 1U], &app->external->samples[app->sample_index], presentation_ms, &app->external->scene);
        const simulation_metrics_t sim = app->metrics;
        const int64_t utc_ms = app->clock.utc_ms;
        const int32_t offset = app->clock.utc_offset_seconds;
        const uint64_t replay_ms = app->replay_ms;
        const uint32_t replay_hash = app->replay_hash;
        if (log_due)
            app->metrics.window_worst_us = 0;
        xSemaphoreGive(app->mutex);
        const uint32_t capture = (uint32_t)(esp_timer_get_time() - capture_start);
        building_clock_surface_t surface;
        ESP_ERROR_CHECK(building_clock_surface_init(&surface, app->buffers[app->back], BOARD_LCD_HRES, BOARD_LCD_VRES, BOARD_LCD_HRES) ? ESP_OK : ESP_ERR_INVALID_SIZE);
        const int64_t render_start = esp_timer_get_time();
        const building_clock_render_stats_t damage = building_clock_render_incremental(&surface, app->buffers[app->back ^ 1U], &app->external->scene, app->render_cache);
        const uint32_t raster = (uint32_t)(esp_timer_get_time() - render_start);
        attempts++;
        dirty_tiles += damage.dirty_tiles;
        copied_tiles += damage.copied_tiles;
        if (damage.dirty_tiles > max_dirty)
            max_dirty = damage.dirty_tiles;
        if (damage.commands > max_commands)
            max_commands = damage.commands;
        fallbacks += damage.full_redraw;
        if (damage.changed_tiles != 0U) {
            ESP_ERROR_CHECK(submit_frame(app));
            frames++;
            const int64_t submitted = esp_timer_get_time();
            if (last_submit_us != 0) {
                const uint32_t interval = (uint32_t)(submitted - last_submit_us);
                interval_total += interval;
                intervals++;
                if (interval < interval_min)
                    interval_min = interval;
                if (interval > interval_max)
                    interval_max = interval;
                const unsigned bin = interval < 20000U ? 0U : interval < 25000U ? 1U : interval < 30000U ? 2U : interval < 40000U ? 3U : interval < 60000U ? 4U : 5U;
                interval_bins[bin]++;
            }
            last_submit_us = submitted;
        }
        unique += damage.changed_tiles != 0U && previous_elapsed != app->external->scene.state.elapsed_ms;
        previous_elapsed = app->external->scene.state.elapsed_ms;
        render_us += raster;
        capture_us += capture;
        wait_us += waiting;
        if (raster > render_max)
            render_max = raster;
        if (capture > capture_max)
            capture_max = capture;
        if (waiting > wait_max)
            wait_max = waiting;
        const int64_t now = esp_timer_get_time();
        if (now - frame_start > CONFIG_BUILDERS_RENDER_PERIOD_MS * 1000)
            late_frames++;
        if (log_due) {
            const building_clock_simulation_state_t* state = &app->external->scene.state;
            builders_log_record_t record = {
                .elapsed_us = (uint64_t)(now - window_start),
                .frames = frames,
                .attempts = attempts,
                .unique = unique,
                .render_us = render_us,
                .capture_us = capture_us,
                .wait_us = wait_us,
                .dirty_tiles = dirty_tiles,
                .copied_tiles = copied_tiles,
                .interval_total = interval_total,
                .steps = sim.steps - previous_metrics.steps,
                .simulation_us = sim.total_us - previous_metrics.total_us,
                .render_max = render_max,
                .capture_max = capture_max,
                .wait_max = wait_max,
                .late_frames = late_frames,
                .max_dirty = max_dirty,
                .max_commands = max_commands,
                .fallbacks = fallbacks,
                .intervals = intervals,
                .interval_min = interval_min,
                .interval_max = interval_max,
                .simulation = sim,
                .internal_free = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                .largest_free = (uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                .psram_free = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                .simulation_stack = (uint32_t)uxTaskGetStackHighWaterMark(app->simulation_task),
                .render_stack = (uint32_t)uxTaskGetStackHighWaterMark(NULL),
                .utc_ms = utc_ms,
                .utc_offset = offset,
                .site_ms = state->elapsed_ms,
                .completed = app->external->scene.metrics.digits_completed,
                .route_failures = app->external->scene.metrics.route_failures,
                .root_seed = app->external->world.replay.root_seed,
                .replay_ms = replay_ms,
                .replay_hash = replay_hash,
                .deaths = state->accident.deaths,
                .retaliation_started = state->retaliation.started,
                .retaliation_completed = state->retaliation.completed,
                .retaliation_cancelled = state->retaliation.cancelled,
                .retaliation_phase = (uint8_t)state->retaliation.phase,
                .attacker = state->retaliation.attacker_id,
                .target = state->retaliation.thrower_id,
                .workers = state->worker_count,
                .jobs = state->used_job_slot_count,
                .loads = state->used_load_slot_count,
                .current_hour = state->current_hour,
                .current_minute = state->current_minute,
                .target_hour = state->target_hour,
                .target_minute = state->target_minute,
                .falling = state->falling_section_count,
                .debris = state->used_debris_slot_count,
            };
            for (unsigned i = 0; i < 6; i++)
                record.interval_bins[i] = interval_bins[i];
            for (unsigned i = 0; i < 4; i++)
                record.phases[i] = (uint8_t)state->digits[i].lifecycle;
            (void)xQueueSend(app->log_queue, &record, 0);
            previous_metrics = sim;
            frames = 0;
            attempts = 0;
            dirty_tiles = 0;
            copied_tiles = 0;
            max_dirty = 0;
            max_commands = 0;
            fallbacks = 0;
            intervals = 0;
            interval_min = UINT32_MAX;
            interval_max = 0;
            interval_total = 0;
            for (unsigned i = 0; i < 6; i++)
                interval_bins[i] = 0;
            unique = 0;
            render_us = 0;
            capture_us = 0;
            wait_us = 0;
            render_max = 0;
            capture_max = 0;
            wait_max = 0;
            late_frames = 0;
            window_start = now;
        }
        /* Skip missed presentation slots instead of issuing a burst to catch
         * up. Simulation backlog is independently retained by its owner. */
        TickType_t period = pdMS_TO_TICKS(CONFIG_BUILDERS_RENDER_PERIOD_MS);
        if (period == 0)
            period = 1;
        const TickType_t tick = xTaskGetTickCount();
        if (tick - wake >= period)
            wake += (tick - wake) / period * period;
        xTaskDelayUntil(&wake, period);
    }
}

static esp_err_t initialize_app(builders_app_t* app, esp_lcd_panel_handle_t panel) {
    building_clock_seed_config_t seed_config = {.mode = BUILDING_CLOCK_SEED_AUTOMATIC};
#if CONFIG_BUILDERS_FIXED_SEED
    char* end;
    const char* seed_text = CONFIG_BUILDERS_ROOT_SEED;
    errno = 0;
    seed_config.fixed_root_seed = strtoull(seed_text, &end, 0);
    if (errno != 0 || seed_text[0] == '-' || end == seed_text || *end != '\0')
        return ESP_ERR_INVALID_ARG;
    seed_config.mode = BUILDING_CLOCK_SEED_FIXED;
#endif
    const uint64_t root = building_clock_seed_resolve_root(&seed_config);
    const building_clock_world_selection_result_t selection = building_clock_select_world(&app->external->world, root, BUILDING_CLOCK_GENERATOR_VERSION);
    if (selection.status > BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK)
        return ESP_FAIL;
    if (building_clock_simulation_init(&app->simulation, &app->external->world, 6U) != BUILDING_CLOCK_SIMULATION_OK)
        return ESP_FAIL;
    app->started_us = esp_timer_get_time();
    synchronize_wall_time(app);
    if (!app->wall_time_valid) {
        building_clock_local_time_t demo = {.date = {.year = 1984, .month = 10, .day = 26}, .hour = 14, .minute = 37};
#if CONFIG_BUILDERS_DEMO_CLOCK
        demo.hour = CONFIG_BUILDERS_DEMO_HOUR;
        demo.minute = CONFIG_BUILDERS_DEMO_MINUTE;
        demo.second = CONFIG_BUILDERS_DEMO_SECOND;
#endif
        int64_t demo_ms;
        if (!building_clock_epoch_ms(&demo, 0, &demo_ms) || building_clock_clock_sync(&app->clock, &app->simulation, &app->external->world, demo_ms, 0) != BUILDING_CLOCK_SIMULATION_OK)
            return ESP_FAIL;
#if CONFIG_BUILDERS_DEMO_CLOCK
        ESP_LOGI(TAG, "profiling clock: 1984-10-26 %02u:%02u:%02u, system time ignored", demo.hour, demo.minute, demo.second);
#else
        ESP_LOGW(TAG, "system time unset: running dated demo until valid system time is supplied");
#endif
    }
    const uint32_t initial_hash = building_clock_replay_state_hash(&app->simulation);
    app->replay_hash = initial_hash;
    app->panel = panel;
    ESP_RETURN_ON_ERROR(esp_lcd_rgb_panel_get_frame_buffer(panel, 2, (void**)&app->buffers[0], (void**)&app->buffers[1]), TAG, "framebuffers");
    app->mutex = xSemaphoreCreateMutex();
    if (app->mutex == NULL)
        return ESP_ERR_NO_MEM;
    app->log_queue = xQueueCreate(1, sizeof(builders_log_record_t));
    if (app->log_queue == NULL) {
        vSemaphoreDelete(app->mutex);
        return ESP_ERR_NO_MEM;
    }
    app->back = 1U;
    const esp_lcd_rgb_panel_event_callbacks_t callbacks = {.on_frame_buf_complete = frame_complete};
    esp_err_t error = esp_lcd_rgb_panel_register_event_callbacks(panel, &callbacks, app);
    if (error != ESP_OK) {
        vQueueDelete(app->log_queue);
        vSemaphoreDelete(app->mutex);
        app->mutex = NULL;
        return error;
    }
    /* Build and submit the first complete frame before main enables backlight.
     * Only the unused back buffer is written, never the active scanout. */
    if (building_clock_scene_capture(&app->external->world, &app->simulation, &app->external->samples[0]) != BUILDING_CLOCK_SCENE_OK)
        error = ESP_FAIL;
    app->external->samples[1] = app->external->samples[0];
    app->external->scene = app->external->samples[0];
    building_clock_surface_t initial;
    if (!building_clock_surface_init(&initial, app->buffers[app->back], BOARD_LCD_HRES, BOARD_LCD_VRES, BOARD_LCD_HRES))
        error = ESP_FAIL;
    if (error == ESP_OK) {
        (void)building_clock_render_incremental(&initial, app->buffers[app->back ^ 1U], &app->external->scene, app->render_cache);
        error = submit_frame(app);
    }
    if (error == ESP_OK && xTaskCreate(simulation_task, "builders_sim", BUILDERS_STACK_BYTES, app, 5, &app->simulation_task) != pdPASS)
        error = ESP_ERR_NO_MEM;
    if (error == ESP_OK && xTaskCreate(log_task, "builders_log", BUILDERS_LOG_STACK_BYTES, app, 1, &app->log_task) != pdPASS)
        error = ESP_ERR_NO_MEM;
    if (error == ESP_OK && xTaskCreate(render_task, "builders_draw", BUILDERS_STACK_BYTES, app, 4, &app->render_task) != pdPASS)
        error = ESP_ERR_NO_MEM;
    if (error != ESP_OK) {
        if (app->log_task != NULL)
            vTaskDelete(app->log_task);
        if (app->simulation_task != NULL) {
            vTaskDelete(app->simulation_task);
            app->simulation_task = NULL;
        }
        const esp_lcd_rgb_panel_event_callbacks_t empty = {0};
        esp_lcd_rgb_panel_register_event_callbacks(panel, &empty, NULL);
        vSemaphoreDelete(app->mutex);
        vQueueDelete(app->log_queue);
        app->mutex = NULL;
        return error;
    }
    ESP_LOGI(TAG, "seed=%016" PRIx64 " requested=%016" PRIx64 " version=%" PRIu32 " attempt=%u family=%u fallback=%u nodes=%u edges=%u", app->external->world.replay.root_seed, root,
             app->external->world.replay.generator_version, app->external->world.replay.generation_attempt, app->external->world.topology_family, selection.fallback_used,
             app->external->world.navigation.node_count, app->external->world.navigation.edge_count);
    ESP_LOGI(TAG, "direct dirty tiles + interpolated poses, sim=50ms presentation=%dms internal=%u B PSRAM scene/world=%u B cache=%u B + stacks=2x%u+%u B; buffers=%p/%p, no third image",
             CONFIG_BUILDERS_RENDER_PERIOD_MS, (unsigned)sizeof(*app), (unsigned)sizeof(*app->external), (unsigned)sizeof(*app->render_cache), BUILDERS_STACK_BYTES, BUILDERS_LOG_STACK_BYTES,
             app->buffers[0], app->buffers[1]);
    ESP_LOGI(TAG, "startup task minimum free stack=%u B", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    ESP_LOGI(TAG, "replay: world=%08" PRIx32 " initial=%08" PRIx32, building_clock_replay_world_hash(&app->external->world), initial_hash);
    const display_rgb_timing_t* lcd = display_get_rgb_timing();
    ESP_LOGI(TAG, "LCD timing=%s PCLK=%" PRIu32 "Hz", lcd->name, lcd->timing.pclk_hz);
    return ESP_OK;
}

esp_err_t building_clock_app_start(esp_lcd_panel_handle_t panel) {
    if (panel == NULL)
        return ESP_ERR_INVALID_ARG;
    if (s_app.external != NULL)
        return ESP_ERR_INVALID_STATE;
    /* Preserve internal DMA/stack headroom: the hot simulation and ISR context
     * stay internal, immutable geometry and the renderer's copy live in PSRAM.
     * This is a startup allocation only; neither runtime loop allocates. */
    s_app.external = heap_caps_calloc(1, sizeof(*s_app.external), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_app.external == NULL)
        return ESP_ERR_NO_MEM;
    s_app.render_cache = heap_caps_calloc(1, sizeof(*s_app.render_cache), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_app.render_cache == NULL) {
        heap_caps_free(s_app.external);
        s_app = (builders_app_t){0};
        return ESP_ERR_NO_MEM;
    }
    const esp_err_t error = initialize_app(&s_app, panel);
    if (error != ESP_OK) {
        heap_caps_free(s_app.external);
        heap_caps_free(s_app.render_cache);
        s_app = (builders_app_t){0};
    }
    return error;
}
