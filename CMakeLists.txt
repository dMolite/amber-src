#*****************************************************************************
# Copyright (c) 2026 Isla Sorna Preservation
#
# File:    CMakeLists.txt
# Purpose: Top-level build description of Amber Render.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#*****************************************************************************

cmake_minimum_required(VERSION 3.24)

project(AmberRender
  VERSION 0.0.1
  DESCRIPTION "Open-source engine reimplementation for Trespasser (1998)"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Dependencies)

add_executable(amber_render
  src/core/config.cpp
  src/core/engine.cpp
  src/core/frame_timer.cpp
  src/core/log.cpp
  src/input/input.cpp
  src/main.cpp
  src/platform/window.cpp
  src/render/gl/gl_loader.cpp)

target_include_directories(amber_render PRIVATE src)

target_link_libraries(amber_render PRIVATE
  SDL3::SDL3
  Jolt
  tomlplusplus::tomlplusplus
  stb)

# Place SDL3 next to the executable so it starts without PATH changes.
add_custom_command(TARGET amber_render POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:amber_render>)

if(MSVC)
  target_compile_options(amber_render PRIVATE /W4 /permissive-)
else()
  target_compile_options(amber_render PRIVATE -Wall -Wextra -Wpedantic)
endif()
