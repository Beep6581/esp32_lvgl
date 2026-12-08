cmake_minimum_required(VERSION 3.16)
project(building_clock_random_tests C)

enable_testing()

add_executable(
    building_clock_random_tests
    "test_building_clock_random.c"
    "../building_clock_random.c"
)

target_include_directories(
    building_clock_random_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_random_tests PRIVATE c_std_11)
target_compile_options(building_clock_random_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_random_tests COMMAND building_clock_random_tests)

add_executable(
    building_clock_generator_tests
    "test_building_clock_generator.c"
    "../building_clock_generator.c"
    "../building_clock_random.c"
    "../building_clock_validation.c"
)

target_include_directories(
    building_clock_generator_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_generator_tests PRIVATE c_std_11)
target_compile_options(building_clock_generator_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_generator_tests COMMAND building_clock_generator_tests)

add_executable(
    building_clock_navigation_tests
    "test_building_clock_navigation.c"
    "../building_clock_complete_validation.c"
    "../building_clock_generator.c"
    "../building_clock_navigation.c"
    "../building_clock_random.c"
    "../building_clock_validation.c"
)

target_include_directories(
    building_clock_navigation_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_navigation_tests PRIVATE c_std_11)
target_compile_options(building_clock_navigation_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_navigation_tests COMMAND building_clock_navigation_tests)

set(
    BUILDING_CLOCK_WORLD_SELECTION_SOURCES
    "../building_clock_complete_validation.c"
    "../building_clock_generator.c"
    "../building_clock_navigation.c"
    "../building_clock_random.c"
    "../building_clock_validation.c"
    "../building_clock_world_selection.c"
)

add_executable(
    building_clock_world_selection_tests
    "test_building_clock_world_selection.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
)

target_include_directories(
    building_clock_world_selection_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_world_selection_tests PRIVATE c_std_11)
target_compile_options(building_clock_world_selection_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_world_selection_tests COMMAND building_clock_world_selection_tests)

add_executable(
    building_clock_fallback_tests
    "test_building_clock_fallback.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
)

target_include_directories(
    building_clock_fallback_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_fallback_tests PRIVATE c_std_11)
target_compile_options(building_clock_fallback_tests PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(building_clock_fallback_tests PRIVATE BUILDING_CLOCK_WORLD_MAX_CANDIDATE_ATTEMPTS=1U)

add_test(NAME building_clock_fallback_tests COMMAND building_clock_fallback_tests)

add_executable(
    building_clock_invalid_fallback_tests
    "test_building_clock_invalid_fallback.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
)

target_include_directories(
    building_clock_invalid_fallback_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_invalid_fallback_tests PRIVATE c_std_11)
target_compile_options(building_clock_invalid_fallback_tests PRIVATE -Wall -Wextra -Werror)
target_compile_definitions(
    building_clock_invalid_fallback_tests
    PRIVATE
        BUILDING_CLOCK_WORLD_MAX_CANDIDATE_ATTEMPTS=1U
        BUILDING_CLOCK_WORLD_FALLBACK_ROOT_SEED=64ULL
        BUILDING_CLOCK_WORLD_FALLBACK_GENERATOR_VERSION=6U
        BUILDING_CLOCK_WORLD_FALLBACK_ATTEMPT=0U
)

add_test(NAME building_clock_invalid_fallback_tests COMMAND building_clock_invalid_fallback_tests)

add_executable(
    building_clock_runtime_navigation_tests
    "test_building_clock_runtime_navigation.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_runtime_navigation.c"
)

target_include_directories(
    building_clock_runtime_navigation_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_runtime_navigation_tests PRIVATE c_std_11)
target_compile_options(building_clock_runtime_navigation_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_runtime_navigation_tests COMMAND building_clock_runtime_navigation_tests)

add_executable(
    building_clock_simulation_tests
    "test_building_clock_simulation.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)

target_include_directories(
    building_clock_simulation_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_simulation_tests PRIVATE c_std_11)
target_compile_options(building_clock_simulation_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_simulation_tests COMMAND building_clock_simulation_tests)

add_executable(
    building_clock_transition_tests
    "test_building_clock_transition.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)

target_include_directories(
    building_clock_transition_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_transition_tests PRIVATE c_std_11)
target_compile_options(building_clock_transition_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_transition_tests COMMAND building_clock_transition_tests)

add_executable(
    building_clock_scene_tests
    "test_building_clock_scene.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_scene.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)

target_include_directories(
    building_clock_scene_tests
    PRIVATE "../include"
)

target_compile_features(building_clock_scene_tests PRIVATE c_std_11)
target_compile_options(building_clock_scene_tests PRIVATE -Wall -Wextra -Werror)

add_test(NAME building_clock_scene_tests COMMAND building_clock_scene_tests)

add_executable(building_clock_site_tests
    "test_building_clock_site.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)
target_include_directories(building_clock_site_tests PRIVATE "../include")
target_compile_features(building_clock_site_tests PRIVATE c_std_11)
target_compile_options(building_clock_site_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_site_tests COMMAND building_clock_site_tests)

add_executable(building_clock_upkeep_tests
    "test_building_clock_upkeep.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_scene.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)
target_include_directories(building_clock_upkeep_tests PRIVATE "../include")
target_compile_features(building_clock_upkeep_tests PRIVATE c_std_11)
target_compile_options(building_clock_upkeep_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_upkeep_tests COMMAND building_clock_upkeep_tests)

add_executable(building_clock_crane_tests
    "test_building_clock_crane.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)
target_include_directories(building_clock_crane_tests PRIVATE "../include")
target_compile_features(building_clock_crane_tests PRIVATE c_std_11)
target_compile_options(building_clock_crane_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_crane_tests COMMAND building_clock_crane_tests 4)

add_executable(building_clock_throughput_tests
    "test_building_clock_throughput.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)
target_include_directories(building_clock_throughput_tests PRIVATE "../include")
target_compile_features(building_clock_throughput_tests PRIVATE c_std_11)
target_compile_options(building_clock_throughput_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_throughput_tests COMMAND building_clock_throughput_tests 8)

add_executable(building_clock_bottleneck_trace
    "trace_building_clock_bottlenecks.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)
target_include_directories(building_clock_bottleneck_trace PRIVATE "../include")
target_compile_features(building_clock_bottleneck_trace PRIVATE c_std_11)
target_compile_options(building_clock_bottleneck_trace PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_bottleneck_single COMMAND building_clock_bottleneck_trace single)
add_test(NAME building_clock_bottleneck_rollover COMMAND building_clock_bottleneck_trace rollover)

add_executable(building_clock_animals_tests
    "test_building_clock_animals.c"
    ${BUILDING_CLOCK_WORLD_SELECTION_SOURCES}
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
    "../building_clock_scene.c"
    "../building_clock_animals.c"
    "../building_clock_accidents.c"
    "../building_clock_simulation.c"
    "../building_clock_upkeep.c"
)
target_include_directories(building_clock_animals_tests PRIVATE "../include")
target_compile_features(building_clock_animals_tests PRIVATE c_std_11)
target_compile_options(building_clock_animals_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_animals_tests COMMAND building_clock_animals_tests 32)

get_target_property(ACCIDENT_TEST_SOURCES building_clock_animals_tests SOURCES)
list(REMOVE_ITEM ACCIDENT_TEST_SOURCES "test_building_clock_animals.c")
add_executable(building_clock_accident_tests "test_building_clock_accidents.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_accident_tests PRIVATE "../include")
target_compile_features(building_clock_accident_tests PRIVATE c_std_11)
target_compile_options(building_clock_accident_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_accident_tests COMMAND building_clock_accident_tests)

add_executable(building_clock_balance_tests "test_building_clock_balance.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_balance_tests PRIVATE "../include")
target_compile_features(building_clock_balance_tests PRIVATE c_std_11)
target_compile_options(building_clock_balance_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_balance_tests COMMAND building_clock_balance_tests)

add_executable(building_clock_retaliation_tests "test_building_clock_retaliation.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_retaliation_tests PRIVATE "../include")
target_compile_features(building_clock_retaliation_tests PRIVATE c_std_11)
target_compile_options(building_clock_retaliation_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_retaliation_tests COMMAND building_clock_retaliation_tests)

add_executable(building_clock_continuous_tests "test_building_clock_continuous.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_continuous_tests PRIVATE "../include")
target_compile_features(building_clock_continuous_tests PRIVATE c_std_11)
target_compile_options(building_clock_continuous_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_continuous_smoke COMMAND building_clock_continuous_tests --minutes 10 --replay)

add_executable(building_clock_clock_tests "test_building_clock_clock.c" "../building_clock_clock.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_clock_tests PRIVATE "../include")
target_compile_features(building_clock_clock_tests PRIVATE c_std_11)
target_compile_options(building_clock_clock_tests PRIVATE -Wall -Wextra -Werror)

# Read-only event observer. Optional compiler coverage measures exact branch
# opportunities without adding diagnostic hooks to the firmware simulation.
add_executable(building_clock_event_review "review_building_clock_events.c" "../building_clock_clock.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_event_review PRIVATE "../include")
target_compile_features(building_clock_event_review PRIVATE c_std_11)
target_compile_options(building_clock_event_review PRIVATE -Wall -Wextra -Werror -O2)
option(BUILDING_CLOCK_EVENT_COVERAGE "Collect host event-review branch counts" OFF)
if(BUILDING_CLOCK_EVENT_COVERAGE)
    target_compile_options(building_clock_event_review PRIVATE --coverage)
    target_link_options(building_clock_event_review PRIVATE --coverage)
endif()
add_test(NAME building_clock_clock_tests COMMAND building_clock_clock_tests)

add_executable(building_clock_event_tests "test_building_clock_events.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_event_tests PRIVATE "../include")
target_compile_features(building_clock_event_tests PRIVATE c_std_11)
target_compile_options(building_clock_event_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_event_tests COMMAND building_clock_event_tests)

add_executable(building_clock_replay_tests "test_building_clock_replay.c" "../building_clock_replay.c" "../building_clock_clock.c" ${ACCIDENT_TEST_SOURCES})
target_include_directories(building_clock_replay_tests PRIVATE "../include")
target_compile_features(building_clock_replay_tests PRIVATE c_std_11)
target_compile_options(building_clock_replay_tests PRIVATE -Wall -Wextra -Werror)
add_test(NAME building_clock_replay_tests COMMAND building_clock_replay_tests)

add_executable(building_clock_collapse_benchmark EXCLUDE_FROM_ALL
    "benchmark_building_clock_collapse.c"
    "../building_clock_geometry.c"
    "../building_clock_runtime_navigation.c"
)
target_include_directories(building_clock_collapse_benchmark PRIVATE "../include")
target_compile_features(building_clock_collapse_benchmark PRIVATE c_std_11)
target_compile_options(building_clock_collapse_benchmark PRIVATE -O2 -Wall -Wextra -Werror)
