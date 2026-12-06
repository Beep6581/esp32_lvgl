/* SDL is a test oracle only. Production drawing has no SDL dependency. */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "building_clock_generator.h"
#include "building_clock_render.h"
#include "building_clock_world_selection.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void check_lines(void) {
    uint16_t pixels[64 * 64];
    building_clock_surface_t surface;
    assert(building_clock_surface_init(&surface, pixels, 64, 64, 64));
    SDL_Surface* reference = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 16, SDL_PIXELFORMAT_RGB565);
    assert(reference != NULL);
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(reference);
    assert(renderer != NULL);
    for (int dy = -24; dy <= 24; dy++) {
        for (int dx = -24; dx <= 24; dx++) {
            memset(pixels, 0, sizeof(pixels));
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            SDL_RenderDrawLine(renderer, 32, 32, 32 + dx, 32 + dy);
            SDL_RenderPresent(renderer);
            building_clock_draw_color(&surface, 255, 255, 255, 255);
            building_clock_draw_line(&surface, 32, 32, 32 + dx, 32 + dy);
            for (int y = 0; y < 64; y++) {
                if (memcmp(pixels + y * 64, (const uint8_t*)reference->pixels + y * reference->pitch, 64 * sizeof(uint16_t)) != 0) {
                    fprintf(stderr, "line mismatch dx=%d dy=%d row=%d\n", dx, dy, y);
                    assert(false);
                }
            }
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(reference);
}

static void check_clip_and_stride(void) {
    uint16_t pixels[10 * 12 + 2];
    for (unsigned i = 0; i < sizeof(pixels) / sizeof(pixels[0]); i++)
        pixels[i] = 0x1234;
    building_clock_surface_t surface;
    assert(!building_clock_surface_init(&surface, pixels, 0, 10, 12));
    assert(!building_clock_surface_init(&surface, pixels, 10, 10, 9));
    assert(building_clock_surface_init(&surface, pixels + 1, 10, 10, 12));
    surface.clip = (building_clock_draw_rect_t){2, 3, 5, 4};
    building_clock_draw_color(&surface, 255, 0, 0, 255);
    const building_clock_draw_rect_t rect = {-20, -20, 100, 100};
    building_clock_draw_fill(&surface, &rect);
    for (int y = 0; y < 10; y++) {
        for (int x = 0; x < 12; x++)
            assert(pixels[1 + y * 12 + x] == (x >= 2 && x < 7 && y >= 3 && y < 7 ? 0xf800 : 0x1234));
    }
    assert(pixels[0] == 0x1234 && pixels[121] == 0x1234);
}

static void check_scene(uint64_t seed, uint8_t hour, uint8_t minute, unsigned frames) {
    static building_clock_world_t world;
    static building_clock_simulation_t simulation, before;
    static building_clock_scene_snapshot_t scene, original, previous;
    static uint16_t first[480 * 480], buffers[2][480 * 480];
    static building_clock_render_cache_t cache;
    unsigned back = 0;
    unsigned maximum_commands = 0, maximum_tiles = 0;
    memset(&cache, 0, sizeof(cache));
    const building_clock_world_selection_result_t result = building_clock_select_world(&world, seed, BUILDING_CLOCK_GENERATOR_VERSION);
    assert(result.status <= BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, hour == 0 ? 23U : 14U, minute == 38 ? 37U : 59U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, hour, minute) == BUILDING_CLOCK_SIMULATION_OK);
    simulation.state.workers[0].drunk_until_ms = 3000U; /* Include swaying motion and its exact expiry in the damage oracle. */
    assert(building_clock_scene_capture(&world, &simulation, &scene) == BUILDING_CLOCK_SCENE_OK);
    for (unsigned frame = 0; frame < frames; frame++) {
        previous = scene;
        assert(building_clock_simulation_step(&simulation, &world, 50).processed_ms == 50);
        assert(building_clock_scene_capture(&world, &simulation, &scene) == BUILDING_CLOCK_SCENE_OK);
        /* Presentation fixtures exercise new damage, expiry and interpolation
         * without changing the construction simulation being compared. */
        if (frame >= 10U && frame < 60U) {
            scene.state.workers[1].balance = (building_clock_balance_t){.started_ms = 500U, .duration_ms = 2500U, .cause = BUILDING_CLOCK_BALANCE_BOTTLE_HEAD, .direction = -1};
            scene.state.bottle_throws[0] = (building_clock_bottle_throw_t){.elapsed_ms = 500U,
                                                                           .direction = 1,
                                                                           .hit_kind = BUILDING_CLOCK_BALANCE_BOTTLE_HEAD,
                                                                           .hit_age_ms = 100U,
                                                                           .hit_worker_id = 1U,
                                                                           .hit_position = {scene.state.workers[1].position.x, (int16_t)(scene.state.workers[1].position.y - 12)}};
        }
        if (frame >= 90U && frame < 180U) {
            scene.state.retaliation = (building_clock_retaliation_t){.started = 1U,
                                                                     .attacker_id = 0U,
                                                                     .thrower_id = 1U,
                                                                     .repetitions = 21U,
                                                                     .phase = frame < 150U ? BUILDING_CLOCK_RETALIATION_STRIKE : BUILDING_CLOCK_RETALIATION_FALL,
                                                                     .phase_elapsed_ms = (frame - (frame < 150U ? 90U : 150U)) * 50U};
            scene.worker_presentation_positions[1] = (building_clock_point_t){(int16_t)(scene.worker_presentation_positions[0].x + 16), scene.worker_presentation_positions[0].y};
        }
        original = scene;
        before = simulation;
        for (unsigned pose = 0; pose < 2; pose++) {
            if (pose == 0)
                building_clock_scene_interpolate(&previous, &original, previous.state.elapsed_ms + 25U, &scene);
            else
                scene = original;
            building_clock_surface_t surface;
            assert(building_clock_surface_init(&surface, first, 480, 480, 480));
            building_clock_render(&surface, &scene, NULL);
            assert(building_clock_surface_init(&surface, buffers[back], 480, 480, 480));
            const building_clock_render_stats_t stats = building_clock_render_incremental(&surface, buffers[back ^ 1U], &scene, &cache);
#ifdef BUILDING_CLOCK_RENDER_EXPECT_OVERFLOW
            assert(stats.full_redraw);
#else
            assert(!stats.full_redraw);
#endif
            if (stats.commands > maximum_commands)
                maximum_commands = stats.commands;
            if (stats.dirty_tiles > maximum_tiles)
                maximum_tiles = stats.dirty_tiles;
            assert(memcmp(first, buffers[back], sizeof(first)) == 0);
            back ^= 1U;
            /* An identical next frame must still synchronize the old back buffer,
             * then produce no damage. This also covers a skipped LCD submission. */
            assert(building_clock_surface_init(&surface, buffers[back], 480, 480, 480));
            const building_clock_render_stats_t repeated = building_clock_render_incremental(&surface, buffers[back ^ 1U], &scene, &cache);
            assert(repeated.dirty_tiles == (stats.full_redraw ? BUILDING_CLOCK_RENDER_TILE_COUNT : 0U));
            assert(memcmp(first, buffers[back], sizeof(first)) == 0);
            back ^= 1U;
        }
        assert(memcmp(&scene, &original, sizeof(scene)) == 0);
        assert(memcmp(&simulation, &before, sizeof(simulation)) == 0);
    }
    printf("Incremental oracle: maximum commands=%u tiles=%u cache=%zu bytes\n", maximum_commands, maximum_tiles, sizeof(cache));
}

static int compare_captures(const char* before, const char* after) {
    SDL_Surface* images[2] = {SDL_LoadBMP(before), SDL_LoadBMP(after)};
    assert(images[0] != NULL && images[1] != NULL);
    SDL_Surface* frames[2] = {SDL_ConvertSurfaceFormat(images[0], SDL_PIXELFORMAT_RGB565, 0), SDL_ConvertSurfaceFormat(images[1], SDL_PIXELFORMAT_RGB565, 0)};
    assert(frames[0] != NULL && frames[1] != NULL && frames[0]->w == frames[1]->w && frames[0]->h == frames[1]->h);
    unsigned differences = 0;
    for (int y = 0; y < frames[0]->h; y++) {
        const uint16_t* a = (const uint16_t*)((const uint8_t*)frames[0]->pixels + y * frames[0]->pitch);
        const uint16_t* b = (const uint16_t*)((const uint8_t*)frames[1]->pixels + y * frames[1]->pitch);
        for (int x = 0; x < frames[0]->w; x++)
            differences += a[x] != b[x];
    }
    printf("RGB565 reference differences: %u pixels (%s)\n", differences, before);
    for (unsigned i = 0; i < 2; i++) {
        SDL_FreeSurface(frames[i]);
        SDL_FreeSurface(images[i]);
    }
    return differences == 0 ? 0 : 1;
}

int main(int argc, char** argv) {
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    if (argc == 3) {
        const int result = compare_captures(argv[1], argv[2]);
        SDL_Quit();
        return result;
    }
    check_lines();
    check_clip_and_stride();
    check_scene(UINT64_C(0x6a09e667f3bcc909), 14, 38, 500);
    if (argc == 2 && strcmp(argv[1], "--batch") == 0) {
        const uint64_t seeds[] = {UINT64_C(0x2827ef2c6643fe98), UINT64_C(0x44b05394719c3d48), UINT64_C(0x6a09e667f3bcc909), UINT64_C(0x811f470770313572), UINT64_C(0xa678d9daf251c133)};
        for (unsigned seed = 0; seed < 5; seed++) {
            check_scene(seeds[seed], 14, 38, 2000);
            check_scene(seeds[seed], 15, 0, 3600);
            check_scene(seeds[seed], 0, 0, 3600);
        }
    }
    SDL_Quit();
    puts("RGB565 renderer: SDL line equivalence, clipped/strided bounds, deterministic read-only snapshots passed");
    return 0;
}
