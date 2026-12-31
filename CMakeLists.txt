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

# A normal build makes amber_render and amber_explorer only. The tests and the
# command line tools are built on request:
#   cmake --build build --target amber_tests
#   cmake --build build --target amber_tools
# The options leave them out of the project altogether.
option(AMBER_BUILD_TESTS "Offer the test suite as the target amber_tests" ON)
option(AMBER_BUILD_TOOLS "Offer the command line tools as the target amber_tools" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Dependencies)

# Warning level for our own targets, not for the dependencies.
function(amber_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

# Programs with a window open no console window on Windows, except in Debug
# builds, where the console shows the log as it is written. The log file is
# written in every build. SDL_main.h provides the WinMain the linker then
# looks for.
function(amber_hide_console target)
  if(MSVC)
    target_link_options(${target} PRIVATE $<$<NOT:$<CONFIG:Debug>>:/SUBSYSTEM:WINDOWS>)
  endif()
endfunction()

# The commit the programs are built from, for their version text: the target
# amber_git_version asks Git at every build and writes generated/git_version.h
# (see cmake/GitVersion.cmake). It is written once while configuring too, so
# the file exists before the first build.
find_package(Git QUIET)
set(AMBER_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(AMBER_GIT_VERSION_COMMAND
  "${CMAKE_COMMAND}"
  "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
  "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
  "-DOUTPUT=${AMBER_GENERATED_DIR}/git_version.h"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GitVersion.cmake")
execute_process(COMMAND ${AMBER_GIT_VERSION_COMMAND})
add_custom_target(amber_git_version
  COMMAND ${AMBER_GIT_VERSION_COMMAND}
  BYPRODUCTS "${AMBER_GENERATED_DIR}/git_version.h"
  VERBATIM)

# Lets a target include git_version.h and writes the file before the target
# is compiled.
function(amber_use_git_version target)
  target_include_directories(${target} PRIVATE "${AMBER_GENERATED_DIR}")
  add_dependencies(${target} amber_git_version)
endfunction()

# Gives a Windows executable its icon (.ico from resources/icons, made by
# tools/make_icons.py) and the version information that Explorer shows under
# Properties > Details: product name, description of what the program does,
# file and product version, copyright and language. SDL uses the first icon of
# the executable for its windows. The resource script is written into the
# build folder, so no .rc file lives in the repository. version is the
# version of the program, major.minor.patch; the product version also names
# the commit, from git_version.h. The file version allows only numbers.
set(AMBER_COPYRIGHT "© 2026 Isla Sorna Preservation")
# Where the project and its releases live; the explorer links to it.
set(AMBER_REPOSITORY_URL "https://github.com/dMolite/amber-src")

function(amber_add_resources target product description icon_file version)
  if(NOT version MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
    message(FATAL_ERROR "The version of ${target} must be major.minor.patch, not '${version}'")
  endif()
  if(WIN32)
    set(version_numbers "${CMAKE_MATCH_1},${CMAKE_MATCH_2},${CMAKE_MATCH_3},0")
    set(resource_file "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
    # 0x0409 is English (United States), 1200 the Unicode code page; the
    # strings are written as UTF-8, which the pragma tells the compiler. The
    # resource compiler joins the two strings of the product version. The file
    # is only rewritten when its content changes, so configuring again does
    # not link the program again.
    file(CONFIGURE OUTPUT "${resource_file}" CONTENT
"#pragma code_page(65001)
#include <winver.h>
#include \"git_version.h\"

1 ICON \"${icon_file}\"

VS_VERSION_INFO VERSIONINFO
FILEVERSION ${version_numbers}
PRODUCTVERSION ${version_numbers}
FILEFLAGSMASK VS_FFI_FILEFLAGSMASK
FILEOS VOS_NT_WINDOWS32
FILETYPE VFT_APP
BEGIN
  BLOCK \"StringFileInfo\"
  BEGIN
    BLOCK \"040904B0\"
    BEGIN
      VALUE \"CompanyName\", \"Isla Sorna Preservation\"
      VALUE \"FileDescription\", \"${description}\"
      VALUE \"FileVersion\", \"${version}\"
      VALUE \"InternalName\", \"${target}\"
      VALUE \"LegalCopyright\", \"${AMBER_COPYRIGHT}\"
      VALUE \"OriginalFilename\", \"${target}.exe\"
      VALUE \"ProductName\", \"${product}\"
      VALUE \"ProductVersion\", \"${version}\" AMBER_GIT_SUFFIX
    END
  END
  BLOCK \"VarFileInfo\"
  BEGIN
    VALUE \"Translation\", 0x0409, 1200
  END
END
" @ONLY)
    target_sources(${target} PRIVATE "${resource_file}")
    amber_use_git_version(${target})
  endif()
endfunction()

# The file formats of the original game. Plain C++ without SDL or OpenGL, so the
# tools and the explorer can use it without the engine. It must not depend on
# anything outside this library (only the header-only math/vector.hpp).
add_library(amber_formats STATIC
  src/formats/audio.cpp
  src/formats/container.cpp
  src/formats/crc32.cpp
  src/formats/lzss.cpp
  src/formats/geometry.cpp
  src/formats/mapping.cpp
  src/formats/material.cpp
  src/formats/obj_export.cpp
  src/formats/program_text.cpp
  src/formats/progress.cpp
  src/formats/object.cpp
  src/formats/region.cpp
  src/formats/scene.cpp
  src/formats/szdd.cpp
  src/formats/terrain.cpp
  src/formats/texture.cpp
  src/formats/texture_directory.cpp
  src/formats/triangle_model.cpp
  src/formats/value_table.cpp)

target_include_directories(amber_formats PUBLIC src)
amber_set_warnings(amber_formats)

# The work on the files of the game that the tools, the viewer and the explorer
# share: opening levels, reading their objects, naming textures, writing files.
# Plain C++ like amber_formats, without SDL or OpenGL. PNG files are written
# by stb_image_write.
add_library(amber_toolkit STATIC
  src/toolkit/entry_details.cpp
  src/toolkit/entry_fields.cpp
  src/toolkit/entry_list.cpp
  src/toolkit/file_names.cpp
  src/toolkit/files.cpp
  src/toolkit/hex_dump.cpp
  src/toolkit/hint_text.cpp
  src/toolkit/level.cpp
  src/toolkit/level_structure.cpp
  src/toolkit/level_triggers.cpp
  src/toolkit/level_tree.cpp
  src/toolkit/placement_details.cpp
  src/toolkit/png.cpp
  src/toolkit/recent_files.cpp
  src/toolkit/scene_blocks.cpp
  src/toolkit/scene_details.cpp
  src/toolkit/sound_cache.cpp
  src/toolkit/sound_collection.cpp
  src/toolkit/sound_list.cpp
  src/toolkit/sound_names.cpp
  src/toolkit/texture_list.cpp
  src/toolkit/textures.cpp
  src/toolkit/trigger_rules.cpp)

target_link_libraries(amber_toolkit PUBLIC amber_formats PRIVATE stb)
amber_set_warnings(amber_toolkit)

# The layers below the engine, shared by the engine, the tools and the tests.
add_library(amber_engine STATIC
  src/audio/audio_device.cpp
  src/audio/openal.cpp
  src/audio/reverb.cpp
  src/audio/sound_buffer.cpp
  src/audio/sound_source.cpp
  src/core/config.cpp
  src/core/console.cpp
  src/core/console_line.cpp
  src/core/frame_statistics.cpp
  src/core/frame_timer.cpp
  src/core/log.cpp
  src/core/log_archive.cpp
  src/core/log_history.cpp
  src/core/measure_run.cpp
  src/game/player_controller.cpp
  src/input/input.cpp
  src/math/matrix.cpp
  src/math/placement.cpp
  src/platform/application.cpp
  src/platform/paths.cpp
  src/platform/platform.cpp
  src/platform/system_info.cpp
  src/platform/window.cpp
  src/render/buffer.cpp
  src/render/framebuffer.cpp
  src/render/gpu_timer.cpp
  src/render/gl/gl_loader.cpp
  src/render/gl_name.cpp
  src/render/imgui_renderer.cpp
  src/render/model_surfaces.cpp
  src/render/render_context.cpp
  src/render/render_state.cpp
  src/render/scene_renderer.cpp
  src/render/shader_program.cpp
  src/render/terrain_tiles.cpp
  src/render/texture_cache.cpp
  src/render/texture.cpp
  src/render/vertex_array.cpp
  src/render/world_renderer.cpp
  src/ui/console_log.cpp
  src/ui/console_view.cpp
  src/ui/details_view.cpp
  src/ui/hardware_view.cpp
  src/ui/imgui_layer.cpp
  src/ui/overlay_text.cpp
  src/ui/sound_triggers.cpp
  src/ui/theme.cpp
  src/ui/toggle_button.cpp
  src/ui/view_choices.cpp
  src/ui/view_marker.cpp
  src/viewer/model_viewer.cpp
  src/viewer/world_viewer.cpp
  src/world/camera.cpp
  src/world/level.cpp
  src/world/mesh_data.cpp
  src/world/picking.cpp
  src/world/player_start.cpp
  src/world/terrain_surface.cpp
  src/world/trigger_states.cpp
  src/world/trigger_volume.cpp
  src/world/world.cpp)

target_include_directories(amber_engine PUBLIC src)
target_link_libraries(amber_engine
  PUBLIC
    amber_toolkit
    SDL3::SDL3
    imgui
  PRIVATE
    Jolt
    OpenAL::OpenAL
    tomlplusplus::tomlplusplus
    stb)
amber_set_warnings(amber_engine)

# The shaders of src/render/shaders, written into shader_sources.hpp whenever
# one of them changes; a new shader file makes CMake look again.
file(GLOB AMBER_SHADERS CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders/*.vert"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders/*.frag")
add_custom_command(
  OUTPUT "${AMBER_GENERATED_DIR}/shader_sources.hpp"
  COMMAND "${CMAKE_COMMAND}"
    "-DSHADER_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders"
    "-DOUTPUT=${AMBER_GENERATED_DIR}/shader_sources.hpp"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedShaders.cmake"
  DEPENDS ${AMBER_SHADERS} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedShaders.cmake"
  COMMENT "Embedding the shaders"
  VERBATIM)
# Writes the generated headers without compiling anything. clang-tidy needs
# them, but no build (tools/check.py builds this target before it).
add_custom_target(amber_generated DEPENDS "${AMBER_GENERATED_DIR}/shader_sources.hpp")
add_dependencies(amber_generated amber_git_version)
add_dependencies(amber_engine amber_generated)
target_include_directories(amber_engine PRIVATE "${AMBER_GENERATED_DIR}")

# The engine. Its version is raised for every release of the engine, apart
# from the version of the explorer.
set(AMBER_RENDER_VERSION 0.0.1 CACHE INTERNAL "Version of Amber Render")
add_executable(amber_render
  src/main.cpp
  src/core/version.cpp
  src/engine/debug_overlay.cpp
  src/engine/engine.cpp
  src/engine/engine_commands.cpp
  src/engine/level_sounds.cpp
  src/engine/level_triggers.cpp
  src/engine/sound_list.cpp
  src/engine/trigger_sounds.cpp
  src/engine/text_queue.cpp
  src/engine/trigger_texts.cpp)
target_link_libraries(amber_render PRIVATE amber_engine)
amber_use_git_version(amber_render)
target_compile_definitions(amber_render PRIVATE
  AMBER_VERSION="${AMBER_RENDER_VERSION}")
amber_set_warnings(amber_render)
amber_hide_console(amber_render)
amber_add_resources(amber_render "Amber Render"
  "Plays Trespasser on a new engine"
  "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/amber-render.ico"
  "${AMBER_RENDER_VERSION}")

# Place SDL3 and OpenAL Soft next to the executables so they start without
# PATH changes, the example settings into the folder of the amber.toml they
# explain, and the loudspeaker of the debug view.
add_custom_command(TARGET amber_render POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE:OpenAL::OpenAL> $<TARGET_FILE_DIR:amber_render>
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:amber_render>/cfg"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/resources/amber.example.toml" "$<TARGET_FILE_DIR:amber_render>/cfg"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:amber_render>/resources"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/resources/sound.png" "$<TARGET_FILE_DIR:amber_render>/resources")

# amber_explorer [file.grf|file.scn]
# The graphical tool to look into the files of the game, built with Dear
# ImGui. It writes files only when the user asks for it.
# It is released on its own, so it has its own version, apart from the version
# of the project. Raise it for every release of the explorer.
set(AMBER_EXPLORER_VERSION 0.0.1 CACHE INTERNAL "Version of the Amber Explorer")
add_executable(amber_explorer
  tools/amber_explorer/entries_panel.cpp
  tools/amber_explorer/explorer.cpp
  tools/amber_explorer/help_windows.cpp
  tools/amber_explorer/hex_panel.cpp
  tools/amber_explorer/layout.cpp
  tools/amber_explorer/log_panel.cpp
  tools/amber_explorer/main.cpp
  tools/amber_explorer/menu.cpp
  tools/amber_explorer/level_panel.cpp
  tools/amber_explorer/loader.cpp
  tools/amber_explorer/model_panel.cpp
  tools/amber_explorer/options_window.cpp
  tools/amber_explorer/properties_panel.cpp
  tools/amber_explorer/sounds_panel.cpp
  tools/amber_explorer/status_bar.cpp
  tools/amber_explorer/texture_panel.cpp
  tools/amber_explorer/textures_panel.cpp
  tools/amber_explorer/widgets.cpp
  src/core/version.cpp)
target_link_libraries(amber_explorer PRIVATE amber_engine imgui)
amber_use_git_version(amber_explorer)
target_compile_definitions(amber_explorer PRIVATE
  AMBER_VERSION="${AMBER_EXPLORER_VERSION}"
  AMBER_COPYRIGHT="${AMBER_COPYRIGHT}"
  AMBER_REPOSITORY_URL="${AMBER_REPOSITORY_URL}")
amber_set_warnings(amber_explorer)
amber_hide_console(amber_explorer)
amber_add_resources(amber_explorer "Amber Explorer"
  "Browse and inspect the game files of Trespasser"
  "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/amber-explorer.ico"
  "${AMBER_EXPLORER_VERSION}")
# SDL3 and OpenAL Soft beside the program, also when only the explorer is
# built, its example settings, and the picture of the Start panel and the
# symbols of the Level panel, which it reads at run time.
add_custom_command(TARGET amber_explorer POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE:OpenAL::OpenAL> $<TARGET_FILE_DIR:amber_explorer>
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:amber_explorer>/cfg"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/amber_explorer.example.toml" "$<TARGET_FILE_DIR:amber_explorer>/cfg"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:amber_explorer>/resources"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/png/amber-explorer_256.png"
    "$<TARGET_FILE_DIR:amber_explorer>/resources/amber-explorer.png"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/sound.png" "$<TARGET_FILE_DIR:amber_explorer>/resources")

if(AMBER_BUILD_TOOLS)
  add_executable(amber_container_list EXCLUDE_FROM_ALL
    tools/container_list.cpp)
  target_link_libraries(amber_container_list PRIVATE amber_toolkit)
  amber_set_warnings(amber_container_list)

  add_executable(amber_container_roundtrip EXCLUDE_FROM_ALL
    tools/container_roundtrip.cpp)
  target_link_libraries(amber_container_roundtrip PRIVATE amber_toolkit)
  amber_set_warnings(amber_container_roundtrip)

  # amber_extract <file.scn|file.grf> [--write <directory> [--force]]
  # Lists the blocks of a level file. With --write it also writes the unpacked
  # container, names.txt, blocks.txt and one file per block (in blocks/, named
  # after its object) into the directory. A directory that is not empty is only
  # used with --force.
  add_executable(amber_extract EXCLUDE_FROM_ALL
    tools/extract.cpp)
  target_link_libraries(amber_extract PRIVATE amber_toolkit)
  amber_set_warnings(amber_extract)

  # amber_export_textures <file.grf> [--write <directory> [--force]]
  # Writes the textures of a level as PNG files, from the .pid and .spz (or
  # .swp) files next to it. Textures that a material names get that name.
  add_executable(amber_export_textures EXCLUDE_FROM_ALL
    tools/export_textures.cpp)
  target_link_libraries(amber_export_textures PRIVATE amber_toolkit)
  amber_set_warnings(amber_export_textures)

  # amber_export_obj <file.grf> [--write <directory> [--force]] [--object <name>]
  #                  [--textures <path>]
  # Writes the models of a level as OBJ and MTL files into <directory>/models.
  # The MTL files point to the pictures of amber_export_textures. Spaces in
  # object names become '_' in the file names.
  add_executable(amber_export_obj EXCLUDE_FROM_ALL
    tools/export_obj.cpp)
  target_link_libraries(amber_export_obj PRIVATE amber_toolkit)
  amber_set_warnings(amber_export_obj)

  add_executable(amber_scene_check EXCLUDE_FROM_ALL
    tools/scene_check.cpp)
  target_link_libraries(amber_scene_check PRIVATE amber_toolkit)
  amber_set_warnings(amber_scene_check)

  add_custom_target(amber_tools)
  add_dependencies(amber_tools
    amber_container_list
    amber_container_roundtrip
    amber_extract
    amber_export_textures
    amber_export_obj
    amber_scene_check)
endif()

if(AMBER_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
