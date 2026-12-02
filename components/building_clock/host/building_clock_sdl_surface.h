#pragma once

#include "building_clock_render.h"
#include <SDL2/SDL.h>
#include <stdlib.h>

/* SDL owns desktop pixels; the same RGB565 rasterizer used on ESP32 writes
 * them directly. SDL is responsible only for presentation and image export. */
static inline building_clock_surface_t* building_clock_sdl_surface_create(SDL_Surface* canvas) {
    if (canvas == NULL || canvas->format->format != SDL_PIXELFORMAT_RGB565)
        return NULL;
    building_clock_surface_t* surface = malloc(sizeof(*surface));
    if (surface != NULL && !building_clock_surface_init(surface, canvas->pixels, canvas->w, canvas->h, (size_t)canvas->pitch / sizeof(uint16_t))) {
        free(surface);
        return NULL;
    }
    return surface;
}
static inline void building_clock_sdl_surface_destroy(building_clock_surface_t* surface) {
    free(surface);
}
static inline void building_clock_sdl_surface_present(building_clock_surface_t* surface) {
    (void)surface;
}
static inline int building_clock_sdl_surface_scale(building_clock_surface_t* surface, float x, float y) {
    if (x != y || (x != 1.0f && x != 4.0f))
        return -1;
    surface->scale = (unsigned)x;
    return 0;
}
