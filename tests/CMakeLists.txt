#*****************************************************************************
# Copyright (c) 2026 Isla Sorna Preservation
#
# File:    CMakeLists.txt
# Purpose: The test suite. Tests create their own data, they never need files
#          of the original game.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#*****************************************************************************

add_executable(amber_tests EXCLUDE_FROM_ALL
  audio/audio_test.cpp
  core/config_test.cpp
  core/console_line_test.cpp
  core/console_test.cpp
  core/frame_statistics_test.cpp
  core/frame_timer_test.cpp
  core/log_archive_test.cpp
  core/log_history_test.cpp
  core/log_test.cpp
  core/measure_run_test.cpp
  core/object_name_test.cpp
  core/stopwatch_test.cpp
  engine/debug_overlay_test.cpp
  engine/level_sounds_test.cpp
  engine/sound_list_test.cpp
  engine/trigger_sounds_test.cpp
  engine/text_queue_test.cpp
  engine/trigger_texts_test.cpp
  formats/audio_test.cpp
  formats/container_test.cpp
  formats/geometry_test.cpp
  formats/mapping_test.cpp
  formats/material_test.cpp
  formats/obj_export_test.cpp
  formats/program_text_test.cpp
  formats/progress_test.cpp
  formats/object_test.cpp
  formats/region_test.cpp
  formats/scene_test.cpp
  formats/szdd_test.cpp
  formats/text_test.cpp
  formats/terrain_test.cpp
  formats/texture_test.cpp
  formats/triangle_model_test.cpp
  formats/value_table_test.cpp
  game/player_controller_test.cpp
  input/input_test.cpp
  main.cpp
  math/matrix_test.cpp
  math/placement_test.cpp
  platform/system_info_test.cpp
  render/view_settings_test.cpp
  toolkit/entry_details_test.cpp
  toolkit/entry_list_test.cpp
  toolkit/file_names_test.cpp
  toolkit/files_test.cpp
  toolkit/hex_dump_test.cpp
  toolkit/hint_text_test.cpp
  toolkit/level_structure_test.cpp
  toolkit/level_triggers_test.cpp
  toolkit/level_test.cpp
  toolkit/level_tree_test.cpp
  toolkit/placement_details_test.cpp
  toolkit/png_test.cpp
  toolkit/recent_files_test.cpp
  toolkit/scene_blocks_test.cpp
  toolkit/scene_details_test.cpp
  toolkit/sound_cache_test.cpp
  toolkit/sound_collection_test.cpp
  toolkit/sound_list_test.cpp
  toolkit/sound_names_test.cpp
  toolkit/texture_list_test.cpp
  toolkit/trigger_rules_test.cpp
  ui/console_view_test.cpp
  ui/overlay_text_test.cpp
  viewer/world_viewer_test.cpp
  world/camera_test.cpp
  world/level_test.cpp
  world/mesh_data_test.cpp
  world/picking_test.cpp
  world/player_start_test.cpp
  world/terrain_surface_test.cpp
  world/trigger_states_test.cpp
  world/trigger_volume_test.cpp
  world/world_test.cpp
  # Not in a library, only the program uses them.
  ${PROJECT_SOURCE_DIR}/src/engine/debug_overlay.cpp
  ${PROJECT_SOURCE_DIR}/src/engine/level_sounds.cpp
  ${PROJECT_SOURCE_DIR}/src/engine/level_triggers.cpp
  ${PROJECT_SOURCE_DIR}/src/engine/sound_list.cpp
  ${PROJECT_SOURCE_DIR}/src/engine/trigger_sounds.cpp
  ${PROJECT_SOURCE_DIR}/src/engine/text_queue.cpp
  ${PROJECT_SOURCE_DIR}/src/engine/trigger_texts.cpp)

target_include_directories(amber_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# The example settings are checked against what the config writes.
target_compile_definitions(amber_tests PRIVATE
  AMBER_RESOURCES="${PROJECT_SOURCE_DIR}/resources")
# stb_image reads the written PNG files back.
target_link_libraries(amber_tests PRIVATE amber_engine doctest::doctest stb)
amber_set_warnings(amber_tests)

# Next to SDL3.dll.
set_target_properties(amber_tests PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

add_test(NAME amber_tests COMMAND amber_tests)
