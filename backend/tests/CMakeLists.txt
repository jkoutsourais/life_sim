FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.15.2
    GIT_SHALLOW    TRUE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)   # match MSVC's default /MD runtime
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Newer clang flags a char8_t conversion inside gtest's printers, and gtest builds
# itself with -Werror. Silence just that warning where the compiler knows it.
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-Wno-character-conversion LIFE_SIM_HAS_WNO_CHAR_CONV)
if (LIFE_SIM_HAS_WNO_CHAR_CONV)
    target_compile_options(gtest PUBLIC -Wno-character-conversion)
endif()

include(GoogleTest)

# One file per area. Each roadmap gate adds/extends files here; the gate is passed
# only when its agreed tests exist and the whole suite is green (see docs/WORKFLOW.md).
add_executable(life_sim_tests
    test_genome.cpp
    test_grn.cpp
    test_physics.cpp
    test_lifecycle.cpp
    test_rng.cpp
    test_determinism.cpp
    test_profile.cpp
    test_bench.cpp
    test_inspect.cpp
    test_motility_cost.cpp
    test_photosynthesis.cpp
    test_mutation.cpp
    test_division.cpp
    test_look.cpp
    test_space.cpp
    test_mating.cpp
    test_family.cpp
    test_field.cpp
    test_clades.cpp
    test_gas.cpp
    test_feeding.cpp
    test_size.cpp
    test_census.cpp
    test_size_cost.cpp
    test_balance_knobs.cpp)
target_link_libraries(life_sim_tests PRIVATE life_sim_core life_sim_bench_lib life_sim_inspect life_sim_look life_sim_record GTest::gtest_main)

target_compile_definitions(life_sim_tests PRIVATE LIFE_SIM_ASSET_DIR="${PROJECT_SOURCE_DIR}/assets")

gtest_discover_tests(life_sim_tests DISCOVERY_MODE PRE_TEST)

# Headless smoke run: half a day, a few cells -> writes a census and exits cleanly.
add_test(NAME headless_smoke
         COMMAND life_sim_headless --cells 50 --days 0.5 --out ${CMAKE_CURRENT_BINARY_DIR}/smoke_runs)

# Python tooling tests (tools/), so ctest / the pre-push hook / CI cover them too.
find_package(Python3 COMPONENTS Interpreter)
if (Python3_FOUND)
    add_test(NAME perf_report_py
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/../tools/tests/test_perf_report.py)
    set_tests_properties(perf_report_py PROPERTIES ENVIRONMENT "PYTHONIOENCODING=utf-8")
    add_test(NAME balance_check_py
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/../tools/tests/test_balance_check.py)
    set_tests_properties(balance_check_py PROPERTIES ENVIRONMENT "PYTHONIOENCODING=utf-8")
    add_test(NAME balance_needed_py
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/../tools/tests/test_balance_needed.py)
    add_test(NAME census_plot_py
             COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/../tools/tests/test_census_plot.py)
    set_tests_properties(census_plot_py PROPERTIES ENVIRONMENT "PYTHONIOENCODING=utf-8")
endif()
