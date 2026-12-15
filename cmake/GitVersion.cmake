#*****************************************************************************
# Copyright (c) 2026 Isla Sorna Preservation
#
# File:    GitVersion.cmake
# Purpose: Writes git_version.h with the commit the programs are built from,
#          for their version text. Runs as a script at every build:
#            cmake -DGIT_EXECUTABLE=<git> -DSOURCE_DIR=<repository>
#                  -DOUTPUT=<git_version.h> -P GitVersion.cmake
#          The file is only rewritten when its content changes, so only the
#          files that show the version are compiled again.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#*****************************************************************************

# Without Git, or outside a repository (sources from an archive), the suffix
# stays empty and the version text is the version alone.
set(commit "")
set(modified FALSE)
if(GIT_EXECUTABLE)
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
    WORKING_DIRECTORY "${SOURCE_DIR}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE commit
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
  if(NOT result EQUAL 0)
    set(commit "")
  endif()
endif()

if(commit)
  # Any change counts, new files too, as for the release packages of
  # tools/dist.py: the program may contain it.
  execute_process(
    COMMAND "${GIT_EXECUTABLE}" status --porcelain
    WORKING_DIRECTORY "${SOURCE_DIR}"
    OUTPUT_VARIABLE changes
    ERROR_QUIET)
  if(NOT changes STREQUAL "")
    set(modified TRUE)
  endif()
endif()

if(commit AND modified)
  set(suffix " (${commit}, modified)")
elseif(commit)
  set(suffix " (${commit})")
else()
  set(suffix "")
endif()

# Macros only: the resource compiler of Windows reads the file too.
file(CONFIGURE OUTPUT "${OUTPUT}" CONTENT "// Written by cmake/GitVersion.cmake at build time; do not edit.
#ifndef AMBER_GIT_VERSION_H
#define AMBER_GIT_VERSION_H

// Appended to the version of a program, such as \" (6fec742)\", or
// \" (6fec742, modified)\" for a build with uncommitted changes.
#define AMBER_GIT_SUFFIX \"@suffix@\"

#endif
" @ONLY)
