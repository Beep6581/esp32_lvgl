idf_component_register(
    SRCS
        "building_clock_model.c"
        "building_clock_clock.c"
        "building_clock_complete_validation.c"
        "building_clock_geometry.c"
        "building_clock_generator.c"
        "building_clock_navigation.c"
        "building_clock_random.c"
        "building_clock_runtime_navigation.c"
        "building_clock_scene.c"
        "building_clock_seed.c"
        "building_clock_animals.c"
        "building_clock_accidents.c"
        "building_clock_simulation.c"
        "building_clock_upkeep.c"
        "building_clock_validation.c"
        "building_clock_world_selection.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_hw_support
)
