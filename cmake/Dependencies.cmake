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
  GIT_TAG        release-3.4.22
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

# --- OpenAL Soft ------------------------------------------------------------
# Its license is the LGPL, so it stays a shared library.
set(LIBTYPE SHARED CACHE STRING "" FORCE)
set(ALSOFT_UTILS OFF CACHE BOOL "" FORCE)
set(ALSOFT_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ALSOFT_TESTS OFF CACHE BOOL "" FORCE)
# It would build itself with C++20 modules on some compilers only; this way it
# is built from its headers everywhere.
set(ALSOFT_ENABLE_MODULES OFF CACHE BOOL "" FORCE)

# 1.24 is the first version that reports a change of the default device.
FetchContent_Declare(OpenAL
  GIT_REPOSITORY https://github.com/kcat/openal-soft.git
  GIT_TAG        1.25.2
  GIT_SHALLOW    TRUE
  PATCH_COMMAND  "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_LIST_DIR}/PatchOpenAL.cmake"
  FIND_PACKAGE_ARGS 1.24 CONFIG)

# --- stb (header-only, no CMake project) ------------------------------------
FetchContent_Declare(stb
  GIT_REPOSITORY https://github.com/nothings/stb.git
  GIT_TAG        6b5799bae8a1fe3792691ef4b72ae26434c3e799)

FetchContent_MakeAvailable(SDL3 JoltPhysics tomlplusplus OpenAL stb)

# The GSL inside OpenAL Soft uses an old form of [[gsl::suppress]], which MSVC
# reports more than 1500 times in one build.
if(MSVC AND openal_SOURCE_DIR)
  get_property(OPENAL_TARGETS DIRECTORY "${openal_SOURCE_DIR}" PROPERTY BUILDSYSTEM_TARGETS)
  foreach(OPENAL_TARGET IN LISTS OPENAL_TARGETS)
    get_target_property(OPENAL_TARGET_TYPE ${OPENAL_TARGET} TYPE)
    if(OPENAL_TARGET_TYPE MATCHES "_LIBRARY$" AND NOT OPENAL_TARGET_TYPE STREQUAL "INTERFACE_LIBRARY")
      target_compile_options(${OPENAL_TARGET} PRIVATE /wd4875)
    endif()
  endforeach()
endif()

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

# --- Dear ImGui (the explorer and the debug overlay of the engine) ---------
# The docking branch: the users arrange the panels of the explorer themselves.
# ImGui has no CMake project; the library is built here from its core and the
# SDL3 and OpenGL 3 backends.
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG        v1.93.1-docking
  GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
  "${imgui_SOURCE_DIR}/imgui.cpp"
  "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp"
  "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp")
# SYSTEM: the compilers and clang-tidy do not report findings inside ImGui.
target_include_directories(imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_link_libraries(imgui PUBLIC SDL3::SDL3)
