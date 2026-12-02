#include "building_clock_art.inc"

void building_clock_render(building_clock_surface_t* renderer, const building_clock_scene_snapshot_t* scene, const building_clock_render_overlays_t* requested) {
    const building_clock_render_overlays_t empty = {0};
    const building_clock_render_overlays_t* overlays = requested != NULL ? requested : &empty;
    if (renderer == NULL || scene == NULL || scene->world == NULL)
        return;
    set_color(renderer, COLOR_BACKGROUND);
    building_clock_draw_clear(renderer);
    draw_locations(renderer, scene->world, overlays->locations);
    draw_platforms(renderer, scene->world);
    draw_ladders(renderer, scene->world);
    draw_machinery(renderer, scene);
    draw_navigation(renderer, scene, overlays);
    draw_digits(renderer, scene, overlays->status);
    draw_temp_structures(renderer, scene);
    draw_falling_and_debris(renderer, scene, overlays->hazards);
    draw_loads(renderer, scene);
    draw_upkeep_stations(renderer, scene);
    draw_site_feedback(renderer, scene);
    draw_debug_areas(renderer, scene, overlays);
    for (int lane = -1; lane <= 1; lane++) {
        for (uint8_t worker = 0; worker < scene->state.worker_count; worker++) {
            if (scene->state.workers[worker].passing_side == lane)
                draw_worker(renderer, scene, worker, overlays->navigation || overlays->worker_routes);
        }
    }
    draw_bottle_throws(renderer, scene);
    draw_accident(renderer, scene);
    draw_animals(renderer, scene);
    draw_date(renderer, scene);
}
