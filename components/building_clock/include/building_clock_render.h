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

#define BUILDING_CLOCK_RENDER_TILE_SIZE 32U
#define BUILDING_CLOCK_RENDER_TILE_COLUMNS 15U
#define BUILDING_CLOCK_RENDER_TILE_COUNT 225U
#ifndef BUILDING_CLOCK_RENDER_MAX_COMMANDS
#define BUILDING_CLOCK_RENDER_MAX_COMMANDS 4096U
#endif

typedef struct {
    int16_t x, y, w, h; /* Line commands use w/h as the second endpoint. */
    uint16_t color, line;
} building_clock_draw_command_t;

/* Presentation-only storage. Caller may place this in PSRAM. Exact primitive
 * comparisons, rather than hashes, determine conservative damage. Overflow
 * falls back to a complete redraw; it never omits artwork. */
typedef struct {
    building_clock_draw_command_t commands[BUILDING_CLOCK_RENDER_MAX_COMMANDS];
    uint8_t dirty[BUILDING_CLOCK_RENDER_TILE_COUNT];
    uint8_t synchronize[BUILDING_CLOCK_RENDER_TILE_COUNT];
    uint32_t count, recording_count;
    uint16_t background;
    bool valid, recording, overflow;
} building_clock_render_cache_t;

typedef struct {
    uint32_t commands;
    uint16_t dirty_tiles, copied_tiles, changed_tiles;
    bool full_redraw;
} building_clock_render_stats_t;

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
    building_clock_render_cache_t* cache;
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

/* Native 480x480 alternative to full redraw. front is the last submitted frame;
 * the caller must first fence reuse of the destination buffer. Zero-initialize
 * cache on startup or whenever buffers/world ownership changes. Both pixel
 * buffers must be distinct. No simulation state or drawing style is retained. */
building_clock_render_stats_t building_clock_render_incremental(building_clock_surface_t* surface, const uint16_t* front, const building_clock_scene_snapshot_t* scene,
                                                                building_clock_render_cache_t* cache);
