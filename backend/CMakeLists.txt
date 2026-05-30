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

# --- target ---
add_executable(life_sim
    main.cpp
    simulation.cpp
    systems.cpp
)

target_link_libraries(life_sim PRIVATE Eigen3::Eigen)