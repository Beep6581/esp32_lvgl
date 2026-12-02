#pragma once

#include "building_clock_scene.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int x, y, w, h;
} building_clock_draw_rect_t;
typedef struct {
    uint8_t r, g, b, a;
} building_clock_draw_color_t;

/* Caller-owned native RGB565 storage. Stride is in pixels, not bytes.
 * Scale is integer nearest-neighbor and normally 1 (larger values are for
 * desktop contact sheets). Clip is in physical destination coordinates. */
typedef struct {
    uint16_t* pixels;
    size_t stride;
    int width, height;
    building_clock_draw_rect_t clip;
    uint16_t color;
    unsigned scale;
} building_clock_surface_t;

typedef struct {
    bool navigation, node_ids, locations, hazards, worker_routes, digit_areas, status;
} building_clock_render_overlays_t;

bool building_clock_surface_init(building_clock_surface_t* surface, uint16_t* pixels, int width, int height, size_t stride);
int building_clock_draw_color(building_clock_surface_t* surface, unsigned r, unsigned g, unsigned b, unsigned a);
int building_clock_draw_fill(building_clock_surface_t* surface, const building_clock_draw_rect_t* rect);
int building_clock_draw_fills(building_clock_surface_t* surface, const building_clock_draw_rect_t* rects, int count);
int building_clock_draw_line(building_clock_surface_t* surface, int x1, int y1, int x2, int y2);
int building_clock_draw_outline(building_clock_surface_t* surface, const building_clock_draw_rect_t* rect);
/* Like the original SDL clear, clears the entire surface, ignoring clip/scale. */
int building_clock_draw_clear(building_clock_surface_t* surface);

/* Full redraw; no allocation, presentation, simulation update or retained art
 * state. NULL overlays selects the uncluttered game scene. */
void building_clock_render(building_clock_surface_t* surface, const building_clock_scene_snapshot_t* scene, const building_clock_render_overlays_t* overlays);
