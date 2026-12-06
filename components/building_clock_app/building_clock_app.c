#include "building_clock_app.h"

#include "board.h"
#include "building_clock_clock.h"
#include "building_clock_generator.h"
#include "building_clock_render.h"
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
#include "freertos/semphr.h"
#include "freertos/task.h"

#define BUILDERS_STACK_BYTES 8192U
#define BUILDERS_LOG_PERIOD_US INT64_C(5000000)
#define BUILDERS_FRAME_TIMEOUT_MS 250U

typedef struct {
    uint64_t steps, total_us;
    uint32_t worst_us, window_worst_us, backlog_ms, worst_backlog_ms, late_steps, errors;
} simulation_metrics_t;

typedef struct {
    building_clock_world_t world;
    building_clock_scene_snapshot_t scene;
} builders_external_t;

typedef struct {
    builders_external_t* external;
    building_clock_simulation_t simulation;
    building_clock_clock_t clock;
    SemaphoreHandle_t mutex;
    TaskHandle_t simulation_task, render_task;
    esp_lcd_panel_handle_t panel;
    uint16_t* buffers[2];
    volatile uint32_t completions;
    uint32_t safe_completion;
    unsigned back;
    bool pending;
    bool wall_time_valid;
    simulation_metrics_t metrics;
    int64_t started_us;
} builders_app_t;

/* Kept off both task stacks. Only the selected app mode compiles this BSS.
 * One simulation owner; one renderer owns its copied scene and both buffers. */
static builders_app_t s_app;
static const char* TAG = "builders";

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
    uint64_t frames = 0, unique = 0, render_us = 0, capture_us = 0, wait_us = 0, previous_elapsed = UINT64_MAX;
    uint32_t render_max = 0, capture_max = 0, wait_max = 0, late_frames = 0;
    simulation_metrics_t previous_metrics = {0};
    for (;;) {
        const int64_t frame_start = esp_timer_get_time();
        ESP_ERROR_CHECK(wait_for_back_buffer(app));
        const uint32_t waiting = (uint32_t)(esp_timer_get_time() - frame_start);
        const bool log_due = esp_timer_get_time() - window_start >= BUILDERS_LOG_PERIOD_US;
        const int64_t capture_start = esp_timer_get_time();
        xSemaphoreTake(app->mutex, portMAX_DELAY);
        const building_clock_scene_status_t status = building_clock_scene_capture(&app->external->world, &app->simulation, &app->external->scene);
        const simulation_metrics_t sim = app->metrics;
        const int64_t utc_ms = app->clock.utc_ms;
        const int32_t offset = app->clock.utc_offset_seconds;
        if (log_due)
            app->metrics.window_worst_us = 0;
        xSemaphoreGive(app->mutex);
        if (status != BUILDING_CLOCK_SCENE_OK) {
            ESP_LOGE(TAG, "invalid scene: %s", building_clock_scene_status_name(status));
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        const uint32_t capture = (uint32_t)(esp_timer_get_time() - capture_start);
        building_clock_surface_t surface;
        ESP_ERROR_CHECK(building_clock_surface_init(&surface, app->buffers[app->back], BOARD_LCD_HRES, BOARD_LCD_VRES, BOARD_LCD_HRES) ? ESP_OK : ESP_ERR_INVALID_SIZE);
        const int64_t render_start = esp_timer_get_time();
        building_clock_render(&surface, &app->external->scene, NULL);
        const uint32_t raster = (uint32_t)(esp_timer_get_time() - render_start);
        ESP_ERROR_CHECK(submit_frame(app));
        frames++;
        unique += previous_elapsed != app->external->scene.state.elapsed_ms;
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
            const uint64_t elapsed = (uint64_t)(now - window_start);
            const uint64_t steps = sim.steps - previous_metrics.steps;
            ESP_LOGI(TAG,
                     "full RGB565: submit=%" PRIu64 ".%01" PRIu64 " FPS unique=%" PRIu64 " frames/%" PRIu64 "ms render=%" PRIu64 "/%" PRIu32 "us capture+lock=%" PRIu64 "/%" PRIu32 "us wait=%" PRIu64
                     "/%" PRIu32 "us late=%" PRIu32,
                     frames * 1000000 / elapsed, frames * 10000000 / elapsed % 10, unique, elapsed / 1000, render_us / frames, render_max, capture_us / frames, capture_max, wait_us / frames, wait_max,
                     late_frames);
            ESP_LOGI(TAG,
                     "sim: steps=%" PRIu64 " mean=%" PRIu64 "us window-max=%" PRIu32 "us worst-ever=%" PRIu32 "us backlog=%" PRIu32 "/%" PRIu32 "ms late-passes=%" PRIu32 " errors=%" PRIu32
                     " | internal=%u largest=%u psram=%u stacks(sim/render)=%u/%u B | workers=%u jobs=%u loads=%u",
                     steps, steps == 0 ? 0 : (sim.total_us - previous_metrics.total_us) / steps, sim.window_worst_us, sim.worst_us, sim.backlog_ms, sim.worst_backlog_ms, sim.late_steps, sim.errors,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)uxTaskGetStackHighWaterMark(app->simulation_task), (unsigned)uxTaskGetStackHighWaterMark(NULL),
                     app->external->scene.state.worker_count, app->external->scene.state.used_job_slot_count, app->external->scene.state.used_load_slot_count);
            building_clock_local_time_t civil;
            if (building_clock_local_time(utc_ms, offset, &civil)) {
                const building_clock_simulation_state_t* state = &app->external->scene.state;
                ESP_LOGI(TAG, "site: ms=%" PRIu64 " clock=%02u:%02u:%02u current=%02u:%02u target=%02u:%02u phases=%u/%u/%u/%u falling=%u debris=%u completed=%" PRIu32 " routes-failed=%" PRIu32,
                         state->elapsed_ms, civil.hour, civil.minute, civil.second, state->current_hour, state->current_minute, state->target_hour, state->target_minute, state->digits[0].lifecycle,
                         state->digits[1].lifecycle, state->digits[2].lifecycle, state->digits[3].lifecycle, state->falling_section_count, state->used_debris_slot_count,
                         app->external->scene.metrics.digits_completed, app->external->scene.metrics.route_failures);
            }
            previous_metrics = sim;
            frames = 0;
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
        xTaskDelayUntil(&wake, pdMS_TO_TICKS(CONFIG_BUILDERS_RENDER_PERIOD_MS));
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
    app->panel = panel;
    ESP_RETURN_ON_ERROR(esp_lcd_rgb_panel_get_frame_buffer(panel, 2, (void**)&app->buffers[0], (void**)&app->buffers[1]), TAG, "framebuffers");
    app->mutex = xSemaphoreCreateMutex();
    if (app->mutex == NULL)
        return ESP_ERR_NO_MEM;
    app->back = 1U;
    const esp_lcd_rgb_panel_event_callbacks_t callbacks = {.on_frame_buf_complete = frame_complete};
    esp_err_t error = esp_lcd_rgb_panel_register_event_callbacks(panel, &callbacks, app);
    if (error != ESP_OK) {
        vSemaphoreDelete(app->mutex);
        app->mutex = NULL;
        return error;
    }
    /* Build and submit the first complete frame before main enables backlight.
     * Only the unused back buffer is written, never the active scanout. */
    if (building_clock_scene_capture(&app->external->world, &app->simulation, &app->external->scene) != BUILDING_CLOCK_SCENE_OK)
        error = ESP_FAIL;
    building_clock_surface_t initial;
    if (!building_clock_surface_init(&initial, app->buffers[app->back], BOARD_LCD_HRES, BOARD_LCD_VRES, BOARD_LCD_HRES))
        error = ESP_FAIL;
    if (error == ESP_OK) {
        building_clock_render(&initial, &app->external->scene, NULL);
        error = submit_frame(app);
    }
    if (error == ESP_OK && xTaskCreate(simulation_task, "builders_sim", BUILDERS_STACK_BYTES, app, 5, &app->simulation_task) != pdPASS)
        error = ESP_ERR_NO_MEM;
    if (error == ESP_OK && xTaskCreate(render_task, "builders_draw", BUILDERS_STACK_BYTES, app, 4, &app->render_task) != pdPASS)
        error = ESP_ERR_NO_MEM;
    if (error != ESP_OK) {
        if (app->simulation_task != NULL) {
            vTaskDelete(app->simulation_task);
            app->simulation_task = NULL;
        }
        const esp_lcd_rgb_panel_event_callbacks_t empty = {0};
        esp_lcd_rgb_panel_register_event_callbacks(panel, &empty, NULL);
        vSemaphoreDelete(app->mutex);
        app->mutex = NULL;
        return error;
    }
    ESP_LOGI(TAG, "seed=%016" PRIx64 " requested=%016" PRIx64 " version=%" PRIu32 " attempt=%u family=%u fallback=%u nodes=%u edges=%u", app->external->world.replay.root_seed, root,
             app->external->world.replay.generator_version, app->external->world.replay.generation_attempt, app->external->world.topology_family, selection.fallback_used,
             app->external->world.navigation.node_count, app->external->world.navigation.edge_count);
    ESP_LOGI(TAG, "direct full redraw, sim=50ms presentation=%dms internal=%u B PSRAM scene/world=%u B + 2x%u B stacks; buffers=%p/%p, no third image", CONFIG_BUILDERS_RENDER_PERIOD_MS,
             (unsigned)sizeof(*app), (unsigned)sizeof(*app->external), BUILDERS_STACK_BYTES, app->buffers[0], app->buffers[1]);
    ESP_LOGI(TAG, "startup task minimum free stack=%u B", (unsigned)uxTaskGetStackHighWaterMark(NULL));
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
    const esp_err_t error = initialize_app(&s_app, panel);
    if (error != ESP_OK) {
        heap_caps_free(s_app.external);
        s_app = (builders_app_t){0};
    }
    return error;
}
