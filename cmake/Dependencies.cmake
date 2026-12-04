#*****************************************************************************
# Copyright (c) 2026 Isla Sorna Preservation
#
# File:    Dependencies.cmake
# Purpose: Fetches third-party libraries at configure time. Versions are
#          pinned. System packages are preferred where the library offers a
#          CMake package. Nothing here is committed to the repository.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#*****************************************************************************

include(FetchContent)

# --- SDL3 -------------------------------------------------------------------
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)

FetchContent_Declare(SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG        release-3.4.20
  GIT_SHALLOW    TRUE
  FIND_PACKAGE_ARGS 3.4 CONFIG)

# --- Jolt Physics -----------------------------------------------------------
set(TARGET_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(TARGET_HELLO_WORLD OFF CACHE BOOL "" FORCE)
set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
set(TARGET_SAMPLES OFF CACHE BOOL "" FORCE)
set(TARGET_VIEWER OFF CACHE BOOL "" FORCE)
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)

FetchContent_Declare(JoltPhysics
  GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
  GIT_TAG        v5.7.0
  GIT_SHALLOW    TRUE
  SOURCE_SUBDIR  Build)

# --- toml++ -----------------------------------------------------------------
set(TOMLPLUSPLUS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(TOMLPLUSPLUS_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(tomlplusplus
  GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
  GIT_TAG        v3.5.1
  GIT_SHALLOW    TRUE
  FIND_PACKAGE_ARGS CONFIG)

# --- stb (header-only, no CMake project) ------------------------------------
FetchContent_Declare(stb
  GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG        6b5799bae8a1fe3792691ef4b72ae26434c3e799)

FetchContent_MakeAvailable(SDL3 JoltPhysics tomlplusplus stb)

# --- doctest (only for the test suite) --------------------------------------
if(AMBER_BUILD_TESTS)
  set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)

  FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG        v2.5.3
    GIT_SHALLOW    TRUE
    FIND_PACKAGE_ARGS 2.4 CONFIG)

  FetchContent_MakeAvailable(doctest)
endif()

# SYSTEM: the compilers do not warn about code inside the stb headers.
add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE "${stb_SOURCE_DIR}")

# --- Dear ImGui (only for the Amber Explorer) -------------------------------
# The docking branch: the users arrange the panels of the explorer themselves.
# ImGui has no CMake project; the library is built here from its core and the
# SDL3 and OpenGL 3 backends.
if(AMBER_BUILD_TOOLS)
  FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.93.1-docking
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(imgui)

  add_library(imgui STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp")
  # SYSTEM: the compilers and clang-tidy do not report findings inside ImGui.
  target_include_directories(imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
  target_link_libraries(imgui PUBLIC SDL3::SDL3)
endif()
