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

static void check_scene(void) {
    static building_clock_world_t world;
    static building_clock_simulation_t simulation, before;
    static building_clock_scene_snapshot_t scene, original;
    static uint16_t first[480 * 480], second[480 * 480];
    const building_clock_world_selection_result_t result = building_clock_select_world(&world, UINT64_C(0x6a09e667f3bcc909), BUILDING_CLOCK_GENERATOR_VERSION);
    assert(result.status <= BUILDING_CLOCK_WORLD_SELECTION_ACCEPTED_FALLBACK);
    assert(building_clock_simulation_init(&simulation, &world, 6U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, 14U, 37U) == BUILDING_CLOCK_SIMULATION_OK);
    assert(building_clock_simulation_set_time(&simulation, &world, 14U, 38U) == BUILDING_CLOCK_SIMULATION_OK);
    for (unsigned frame = 0; frame < 500; frame++) {
        assert(building_clock_simulation_step(&simulation, &world, 50).processed_ms == 50);
        assert(building_clock_scene_capture(&world, &simulation, &scene) == BUILDING_CLOCK_SCENE_OK);
        original = scene;
        before = simulation;
        building_clock_surface_t surface;
        assert(building_clock_surface_init(&surface, first, 480, 480, 480));
        building_clock_render(&surface, &scene, NULL);
        assert(building_clock_surface_init(&surface, second, 480, 480, 480));
        building_clock_render(&surface, &scene, NULL);
        assert(memcmp(first, second, sizeof(first)) == 0);
        assert(memcmp(&scene, &original, sizeof(scene)) == 0);
        assert(memcmp(&simulation, &before, sizeof(simulation)) == 0);
    }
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
    check_scene();
    SDL_Quit();
    puts("RGB565 renderer: SDL line equivalence, clipped/strided bounds, deterministic read-only snapshots passed");
    return 0;
}
