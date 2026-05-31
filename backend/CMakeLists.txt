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
set(EIGEN_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(EIGEN_BUILD_DOC OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(eigen)

FetchContent_Declare(
    raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG        5.5
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

# D3: Dear ImGui via rlImGui (Raylib_5_5 matches raylib 5.5)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.92.8
)
FetchContent_Declare(
    rlimgui
    GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
    GIT_TAG        Raylib_5_5
)
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
    FetchContent_Populate(imgui)
    add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
    )
    target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR})
endif()

FetchContent_GetProperties(rlimgui)
if(NOT rlimgui_POPULATED)
    FetchContent_Populate(rlimgui)
    add_library(rlimgui STATIC ${rlimgui_SOURCE_DIR}/rlImGui.cpp)
    target_link_libraries(rlimgui PUBLIC imgui raylib)
    target_include_directories(rlimgui PUBLIC ${rlimgui_SOURCE_DIR})
endif()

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
    target_link_libraries(life_sim PRIVATE raylib rlimgui)
    target_include_directories(life_sim PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${imgui_SOURCE_DIR}
        ${rlimgui_SOURCE_DIR}
    )
endif()

# clangd (Cursor C++ extension) needs clang-cl + /imsvc in compile_commands on Windows.
if(WIN32)
    add_custom_command(
        TARGET life_sim POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E echo "Patching compile_commands.json for clangd..."
        COMMAND python ${CMAKE_CURRENT_SOURCE_DIR}/tools/patch_compile_commands_for_clangd.py
                ${CMAKE_BINARY_DIR}/compile_commands.json
        VERBATIM
    )
    execute_process(
        COMMAND python ${CMAKE_CURRENT_SOURCE_DIR}/tools/patch_compile_commands_for_clangd.py
                ${CMAKE_BINARY_DIR}/compile_commands.json
        RESULT_VARIABLE _clangd_patch_result
    )
endif()