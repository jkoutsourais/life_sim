cmake_minimum_required(VERSION 3.20)
project(life_sim CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- dependencies ---
include(FetchContent)

FetchContent_Declare(
    eigen
    GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
    GIT_TAG        3.4.0
)
FetchContent_MakeAvailable(eigen)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG        5.5
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

# --- sim (+ optional in-process dev renderer) ---
set(LIFE_SIM_SOURCES
    main.cpp
    simulation.cpp
    systems.cpp
)

add_executable(life_sim ${LIFE_SIM_SOURCES})

target_link_libraries(life_sim PRIVATE Eigen3::Eigen)

# D1: add backend/renderer.cpp (+ backend/renderer.h); CMake picks up raylib automatically
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/renderer.cpp")
    target_sources(life_sim PRIVATE renderer.cpp)
    target_link_libraries(life_sim PRIVATE raylib)
endif()