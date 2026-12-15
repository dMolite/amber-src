#*****************************************************************************
# Copyright (c) 2026 Isla Sorna Preservation
#
# File:    EmbedShaders.cmake
# Purpose: Writes shader_sources.hpp with every shader of src/render/shaders
#          as a string, so that the programs carry them and read no files at
#          run time. Runs as a script when a shader changes:
#            cmake -DSHADER_DIR=<src/render/shaders>
#                  -DOUTPUT=<shader_sources.hpp> -P EmbedShaders.cmake
#          scene.vert becomes amber::shaders::SCENE_VERT. The file is only
#          rewritten when its content changes.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#*****************************************************************************

file(GLOB shaders "${SHADER_DIR}/*.vert" "${SHADER_DIR}/*.frag")
list(SORT shaders)

set(content "// Written by cmake/EmbedShaders.cmake from src/render/shaders. Do not edit.\n")
string(APPEND content "#pragma once\n\nnamespace amber::shaders\n{\n")
foreach(shader IN LISTS shaders)
  get_filename_component(name "${shader}" NAME)
  string(REPLACE "." "_" constant "${name}")
  string(TOUPPER "${constant}" constant)

  # Every byte as an escape, in short pieces that the compiler joins: so no
  # character of the shader can end the string, and no piece gets too long.
  file(READ "${shader}" hex HEX)
  string(LENGTH "${hex}" length)
  string(APPEND content "\n// ${name}\ninline constexpr const char* ${constant} =")
  # 32 bytes, so 64 hexadecimal digits, per piece.
  foreach(start RANGE 0 ${length} 64)
    if(start LESS length)
      string(SUBSTRING "${hex}" ${start} 64 piece)
      string(REGEX REPLACE "([0-9a-f][0-9a-f])" "\\\\x\\1" piece "${piece}")
      string(APPEND content "\n    \"${piece}\"")
    endif()
  endforeach()
  if(length EQUAL 0)
    string(APPEND content " \"\"")
  endif()
  string(APPEND content ";\n")
endforeach()
string(APPEND content "\n} // namespace amber::shaders\n")

set(old "")
if(EXISTS "${OUTPUT}")
  file(READ "${OUTPUT}" old)
endif()
if(NOT old STREQUAL content)
  file(WRITE "${OUTPUT}" "${content}")
endif()
