cmake_minimum_required(VERSION 3.24)
project(life_sim CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LIFE_SIM_BUILD_APP   "Build the raylib/ImGui dev app" ON)
option(LIFE_SIM_BUILD_TESTS "Build the test suite"           ON)
option(LIFE_SIM_TRACY       "Instrument with Tracy (on-demand: ~free until the viewer connects)" ON)

include(FetchContent)

# --- Eigen (header-only) ---
# Download only; Eigen's own CMakeLists is skipped (SOURCE_SUBDIR points nowhere). It
# probes for a Fortran compiler, which breaks Ninja + MSVC on CI runners that have MinGW.
FetchContent_Declare(eigen
    GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
    GIT_TAG        3.4.0
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  _headers_only)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(eigen)
add_library(eigen_headers INTERFACE)
target_include_directories(eigen_headers SYSTEM INTERFACE ${eigen_SOURCE_DIR})
add_library(Eigen3::Eigen ALIAS eigen_headers)

# --- the simulation core (no graphics; renderer reads it, never the reverse) ---
add_library(life_sim_core STATIC
    src/sim/simulation.cpp
    src/sim/systems.cpp
    src/sim/mutation.cpp
    src/sim/spatial_hash.cpp
    src/sim/field.cpp
    src/sim/params.cpp)
target_include_directories(life_sim_core PUBLIC src/sim)
target_link_libraries(life_sim_core PUBLIC Eigen3::Eigen)

# --- Tracy profiler client (viewer: tracy-profiler.exe from the SAME release tag) ---
if (LIFE_SIM_TRACY)
    FetchContent_Declare(tracy
        GIT_REPOSITORY https://github.com/wolfpld/tracy.git
        GIT_TAG        v0.11.1
        GIT_SHALLOW    TRUE)
    set(TRACY_ENABLE    ON CACHE BOOL "" FORCE)
    set(TRACY_ON_DEMAND ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(tracy)

    target_link_libraries(life_sim_core PUBLIC Tracy::TracyClient)
    target_compile_definitions(life_sim_core PUBLIC LIFE_SIM_TRACY)
endif()

# --- inspector logic (graphics-free so it can be tested; the app draws it) ---
add_library(life_sim_inspect STATIC src/inspect/inspect.cpp src/inspect/clades.cpp)
target_include_directories(life_sim_inspect PUBLIC src/inspect)
target_link_libraries(life_sim_inspect PUBLIC life_sim_core)

# --- look: colours, lenses, water tint (graphics-free so it can be tested) ---
# --- census recording (graphics-free; the app writes runs/<stamp>_seed<seed>/census.jsonl) ---
find_package(Git QUIET)
set(LIFE_SIM_COMMIT "unknown")
if (GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
                    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
                    OUTPUT_VARIABLE LIFE_SIM_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
add_library(life_sim_record STATIC src/record/census.cpp)
target_include_directories(life_sim_record PUBLIC src/record)
target_link_libraries(life_sim_record PUBLIC life_sim_core life_sim_inspect)
target_compile_definitions(life_sim_record PRIVATE LIFE_SIM_COMMIT="${LIFE_SIM_COMMIT}")

# --- headless runner: long runs with no window, census only ---
add_executable(life_sim_headless src/headless/main.cpp)
target_link_libraries(life_sim_headless PRIVATE life_sim_record)

add_library(life_sim_look STATIC src/look/look.cpp)
target_include_directories(life_sim_look PUBLIC src/look)
target_link_libraries(life_sim_look PUBLIC life_sim_core)

# --- headless benchmark (per-commit perf report; see docs/gates/01b-perf-report.md) ---
add_library(life_sim_bench_lib STATIC bench/bench.cpp)
target_include_directories(life_sim_bench_lib PUBLIC bench)
target_link_libraries(life_sim_bench_lib PUBLIC life_sim_core)

add_executable(life_sim_bench bench/bench_main.cpp)
target_link_libraries(life_sim_bench PRIVATE life_sim_bench_lib)

# --- the dev app ---
if (LIFE_SIM_BUILD_APP)
    # raylib (brings its own platform/system libs)
    FetchContent_Declare(raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG        5.5
        GIT_SHALLOW    TRUE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(raylib)

    # Dear ImGui + rlImGui (header/source only; no CMake of their own)
    FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.92.8
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(imgui)

    FetchContent_Declare(rlimgui
        GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
        GIT_TAG        Raylib_5_5)
    FetchContent_MakeAvailable(rlimgui)

    # ImPlot: plots for ImGui (inspector history, later the population dashboard).
    # Pinned to a commit: the last tagged release (v0.16) predates ImGui 1.92.
    FetchContent_Declare(implot
        GIT_REPOSITORY https://github.com/epezent/implot.git
        GIT_TAG        851cdbdd60d1dfb64c23e987969694de0f547a6b)
    FetchContent_MakeAvailable(implot)

    add_library(imgui_rl STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${rlimgui_SOURCE_DIR}/rlImGui.cpp
        ${implot_SOURCE_DIR}/implot.cpp
        ${implot_SOURCE_DIR}/implot_items.cpp)
    target_include_directories(imgui_rl PUBLIC ${imgui_SOURCE_DIR} ${rlimgui_SOURCE_DIR} ${implot_SOURCE_DIR})
    target_link_libraries(imgui_rl PUBLIC raylib)

    add_executable(life_sim
        src/app/main.cpp
        src/app/renderer.cpp
        src/app/profiler_panel.cpp
        src/app/inspector_panel.cpp
        src/app/toolbar.cpp)
    target_link_libraries(life_sim PRIVATE life_sim_core life_sim_inspect life_sim_look life_sim_record raylib imgui_rl)

    # shaders etc. live in backend/assets; copied next to the exe on EVERY build (its own
    # target, so editing only a shader still updates the copy — a POST_BUILD step wouldn't)
    add_custom_target(life_sim_assets ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${PROJECT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:life_sim>/assets
        COMMENT "Copying assets")
    add_dependencies(life_sim life_sim_assets)
endif()

# --- tests ---
if (LIFE_SIM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
