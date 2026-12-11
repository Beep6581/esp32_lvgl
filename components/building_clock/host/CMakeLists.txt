cmake_minimum_required(VERSION 3.16)
project(building_clock_viewer C)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(PNG REQUIRED IMPORTED_TARGET libpng)

set(BUILDING_CLOCK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_executable(
    building_clock_viewer
    "building_clock_viewer.c"
    "${BUILDING_CLOCK_DIR}/building_clock_render.c"
    "${BUILDING_CLOCK_DIR}/building_clock_raster.c"
    "${BUILDING_CLOCK_DIR}/building_clock_clock.c"
    "../../pixel_font/glcdfont_5x7.c"
    "${BUILDING_CLOCK_DIR}/building_clock_complete_validation.c"
    "${BUILDING_CLOCK_DIR}/building_clock_geometry.c"
    "${BUILDING_CLOCK_DIR}/building_clock_generator.c"
    "${BUILDING_CLOCK_DIR}/building_clock_navigation.c"
    "${BUILDING_CLOCK_DIR}/building_clock_random.c"
    "${BUILDING_CLOCK_DIR}/building_clock_replay.c"
    "${BUILDING_CLOCK_DIR}/building_clock_runtime_navigation.c"
    "${BUILDING_CLOCK_DIR}/building_clock_scene.c"
    "${BUILDING_CLOCK_DIR}/building_clock_animals.c"
    "${BUILDING_CLOCK_DIR}/building_clock_accidents.c"
    "${BUILDING_CLOCK_DIR}/building_clock_simulation.c"
    "${BUILDING_CLOCK_DIR}/building_clock_upkeep.c"
    "${BUILDING_CLOCK_DIR}/building_clock_validation.c"
    "${BUILDING_CLOCK_DIR}/building_clock_world_selection.c"
)

target_include_directories(
    building_clock_viewer
    PRIVATE
        "${BUILDING_CLOCK_DIR}/include"
        "../../pixel_font/include"
)

target_compile_features(building_clock_viewer PRIVATE c_std_11)
target_compile_options(building_clock_viewer PRIVATE -Wall -Wextra -Werror)
target_link_libraries(building_clock_viewer PRIVATE PkgConfig::SDL2 PkgConfig::PNG)

enable_testing()
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME building_clock_serial_summary COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_builders_serial.py")
    set_tests_properties(building_clock_serial_summary PROPERTIES ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
    add_test(NAME building_clock_replay_comparison COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_builders_replay.py")
    set_tests_properties(building_clock_replay_comparison PROPERTIES ENVIRONMENT "PYTHONDONTWRITEBYTECODE=1")
endif()
add_test(NAME building_clock_help COMMAND building_clock_viewer --help)
set_tests_properties(building_clock_help PROPERTIES PASS_REGULAR_EXPRESSION "4 continuous")
add_test(NAME building_clock_invalid_date COMMAND building_clock_viewer --clock-start 2100-02-29T14:37:40)
set_tests_properties(building_clock_invalid_date PROPERTIES WILL_FAIL TRUE)
add_test(NAME building_clock_conflicting_clocks COMMAND building_clock_viewer --live-clock --clock-start 2026-12-31T23:59:59)
set_tests_properties(building_clock_conflicting_clocks PROPERTIES WILL_FAIL TRUE)
add_test(NAME building_clock_calendar_capture COMMAND building_clock_viewer --clock-start 2024-02-28T23:59:59 --duration-ms 1000 --screenshot "${CMAKE_CURRENT_BINARY_DIR}/calendar.png")
set_tests_properties(building_clock_calendar_capture PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" PASS_REGULAR_EXPRESSION "Clock: demo 2024-02-28")
add_test(NAME building_clock_live_capture COMMAND building_clock_viewer --live-clock --duration-ms 0 --screenshot "${CMAKE_CURRENT_BINARY_DIR}/live.png")
set_tests_properties(building_clock_live_capture PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" PASS_REGULAR_EXPRESSION "Clock: live")
add_test(NAME building_clock_invalid_sequence_start COMMAND building_clock_viewer --sequence-start-ms 50)
set_tests_properties(building_clock_invalid_sequence_start PROPERTIES WILL_FAIL TRUE ENVIRONMENT "SDL_VIDEODRIVER=dummy")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/continuous_probe")
add_test(NAME building_clock_late_sequence COMMAND building_clock_viewer --scenario continuous --sequence-start-ms 120000 --sequence "${CMAKE_CURRENT_BINARY_DIR}/continuous_probe" --duration-ms 50 --frame-ms 50)
set_tests_properties(building_clock_late_sequence PROPERTIES PASS_REGULAR_EXPRESSION "Sequence starts at simulation ms=120000" ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_test(NAME building_clock_invalid_scenario COMMAND building_clock_viewer --scenario typo)
foreach(retaliation_seed 6a09e667f3bcc909 44b05394719c3d48 a678d9daf251c133 811f470770313572 2827ef2c6643fe98)
    add_test(NAME building_clock_retaliation_${retaliation_seed} COMMAND building_clock_viewer --seed 0x${retaliation_seed} --scenario retaliation --duration-ms 30000 --screenshot "${CMAKE_CURRENT_BINARY_DIR}/retaliation_${retaliation_seed}.png")
    set_tests_properties(building_clock_retaliation_${retaliation_seed} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" PASS_REGULAR_EXPRESSION "completed=1 cancelled=0 deaths=1 replacements=1")
endforeach()
set_tests_properties(building_clock_invalid_scenario PROPERTIES WILL_FAIL TRUE)
add_test(NAME building_clock_character_animation COMMAND building_clock_viewer --animation-check)
set_tests_properties(building_clock_character_animation PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_test(NAME building_clock_animal_story COMMAND building_clock_viewer --animal-check)
set_tests_properties(building_clock_animal_story PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")

# Diagnostic draw-only benchmark; normal viewer builds do not need this target.
add_executable(building_clock_render_benchmark EXCLUDE_FROM_ALL
    "benchmark_building_clock_render.c"
    "${BUILDING_CLOCK_DIR}/building_clock_render.c"
    "${BUILDING_CLOCK_DIR}/building_clock_raster.c"
    "../../pixel_font/glcdfont_5x7.c"
    "${BUILDING_CLOCK_DIR}/building_clock_geometry.c"
)
target_include_directories(building_clock_render_benchmark PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_render_benchmark PRIVATE c_std_11)
target_compile_options(building_clock_render_benchmark PRIVATE -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections)
target_link_options(building_clock_render_benchmark PRIVATE -Wl,--gc-sections)
target_link_libraries(building_clock_render_benchmark PRIVATE PkgConfig::SDL2 PkgConfig::PNG)

# Diagnostic targets reuse simulation sources, not a second behavior model.
get_target_property(VIEWER_SOURCES building_clock_viewer SOURCES)
list(REMOVE_ITEM VIEWER_SOURCES "building_clock_viewer.c")
# GNU linker wrapping counts real route calls without touching production code.
add_executable(building_clock_route_profile EXCLUDE_FROM_ALL "profile_building_clock_routes.c" ${VIEWER_SOURCES})
target_include_directories(building_clock_route_profile PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_route_profile PRIVATE c_std_11)
target_compile_options(building_clock_route_profile PRIVATE -O2 -Wall -Wextra -Werror -UNDEBUG)
target_link_options(building_clock_route_profile PRIVATE -Wl,--wrap=building_clock_find_route)
add_executable(building_clock_render_tests "test_building_clock_render.c" ${VIEWER_SOURCES})
target_include_directories(building_clock_render_tests PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_render_tests PRIVATE c_std_11)
target_compile_options(building_clock_render_tests PRIVATE -Wall -Wextra -Werror)
target_link_libraries(building_clock_render_tests PRIVATE PkgConfig::SDL2 PkgConfig::PNG)
add_test(NAME building_clock_rgb565_render COMMAND building_clock_render_tests)
set_tests_properties(building_clock_rgb565_render PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_executable(building_clock_render_fallback_tests "test_building_clock_render.c" ${VIEWER_SOURCES})
target_include_directories(building_clock_render_fallback_tests PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_render_fallback_tests PRIVATE c_std_11)
target_compile_options(building_clock_render_fallback_tests PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(building_clock_render_fallback_tests PRIVATE BUILDING_CLOCK_RENDER_MAX_COMMANDS=16U BUILDING_CLOCK_RENDER_EXPECT_OVERFLOW=1)
target_link_libraries(building_clock_render_fallback_tests PRIVATE PkgConfig::SDL2 PkgConfig::PNG)
add_test(NAME building_clock_rgb565_overflow COMMAND building_clock_render_fallback_tests)
set_tests_properties(building_clock_rgb565_overflow PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_executable(building_clock_break_animation_tests "test_building_clock_break_animation.c" ${VIEWER_SOURCES})
target_include_directories(building_clock_break_animation_tests PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_break_animation_tests PRIVATE c_std_11)
target_compile_options(building_clock_break_animation_tests PRIVATE -Wall -Wextra -Werror)
target_link_libraries(building_clock_break_animation_tests PRIVATE PkgConfig::SDL2 PkgConfig::PNG)
add_test(NAME building_clock_break_animation COMMAND building_clock_break_animation_tests)
set_tests_properties(building_clock_break_animation PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/remaining_animation_check")
add_test(NAME building_clock_remaining_animation_studies COMMAND building_clock_break_animation_tests --remaining-studies "${CMAKE_CURRENT_BINARY_DIR}/remaining_animation_check" CHECK)
set_tests_properties(building_clock_remaining_animation_studies PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/followup_animation_check")
add_test(NAME building_clock_followup_animation_studies COMMAND building_clock_break_animation_tests --followup-studies "${CMAKE_CURRENT_BINARY_DIR}/followup_animation_check" CHECK)
set_tests_properties(building_clock_followup_animation_studies PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")

add_executable(building_clock_accident_render_tests "test_building_clock_accidents_render.c" ${VIEWER_SOURCES})
target_include_directories(building_clock_accident_render_tests PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_accident_render_tests PRIVATE c_std_11)
target_compile_options(building_clock_accident_render_tests PRIVATE -Wall -Wextra -Werror)
target_link_libraries(building_clock_accident_render_tests PRIVATE PkgConfig::SDL2 PkgConfig::PNG)
add_test(NAME building_clock_accident_render COMMAND building_clock_accident_render_tests)
set_tests_properties(building_clock_accident_render PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")

add_executable(building_clock_animal_render_tests "test_building_clock_animals_render.c" ${VIEWER_SOURCES})
target_include_directories(building_clock_animal_render_tests PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_animal_render_tests PRIVATE c_std_11)
target_compile_options(building_clock_animal_render_tests PRIVATE -Wall -Wextra -Werror)
target_link_libraries(building_clock_animal_render_tests PRIVATE PkgConfig::SDL2 PkgConfig::PNG)
add_test(NAME building_clock_animal_render COMMAND building_clock_animal_render_tests)
set_tests_properties(building_clock_animal_render PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_test(NAME building_clock_cat_contact_sheet COMMAND building_clock_animal_render_tests --cat-faces "${CMAKE_CURRENT_BINARY_DIR}/cat_face_choices.png")
set_tests_properties(building_clock_cat_contact_sheet PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_test(NAME building_clock_cat_eye_sheet COMMAND building_clock_animal_render_tests --cat-eyes "${CMAKE_CURRENT_BINARY_DIR}/cat_C_eye_choices.png")
set_tests_properties(building_clock_cat_eye_sheet PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_test(NAME building_clock_cat_c4_sheet COMMAND building_clock_animal_render_tests --cat-c4 "${CMAKE_CURRENT_BINARY_DIR}/cat_C4_eye_choices.png")
set_tests_properties(building_clock_cat_c4_sheet PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")
add_test(NAME building_clock_mouse_contact_sheet COMMAND building_clock_animal_render_tests --mouse-sheet "${CMAKE_CURRENT_BINARY_DIR}/mouse_contact_sheet.png")
set_tests_properties(building_clock_mouse_contact_sheet PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy")

add_executable(building_clock_living_trace EXCLUDE_FROM_ALL "trace_building_clock_living.c" ${VIEWER_SOURCES})
target_include_directories(building_clock_living_trace PRIVATE "${BUILDING_CLOCK_DIR}/include" "../../pixel_font/include")
target_compile_features(building_clock_living_trace PRIVATE c_std_11)
target_compile_definitions(building_clock_living_trace PRIVATE BUILDING_CLOCK_TRACE_UPKEEP)
target_compile_options(building_clock_living_trace PRIVATE -Wall -Wextra -Werror)
target_link_libraries(building_clock_living_trace PRIVATE PkgConfig::SDL2 PkgConfig::PNG)
