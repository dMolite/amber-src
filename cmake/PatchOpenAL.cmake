#*****************************************************************************
# Copyright (c) 2026 Isla Sorna Preservation
#
# File:    PatchOpenAL.cmake
# Purpose: Changes one line of OpenAL Soft 1.25.2, which MSVC 14.52 does not
#          compile: it takes the address of unique_ptr::operator*. Runs in the
#          folder of the downloaded sources, also more than once. Not needed
#          with the next version, which no longer has the line.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#*****************************************************************************

set(FILE_NAME "alc/alc.cpp")
set(OLD_TEXT "std::views::transform(&ContextBase::EffectSlotCluster::operator*)")
# The license asks for a note in a changed file.
set(NEW_TEXT "/* Changed for Amber Render, 2026-12-23: a lambda instead of the address of operator*. */
            std::views::transform([](auto &cluster) -> auto& { return *cluster; })")

file(READ "${FILE_NAME}" CONTENT)
string(FIND "${CONTENT}" "${NEW_TEXT}" DONE)
if(NOT DONE EQUAL -1)
  return()
endif()
string(FIND "${CONTENT}" "${OLD_TEXT}" FOUND)
if(FOUND EQUAL -1)
  message(FATAL_ERROR "The line to change was not found in ${FILE_NAME} of OpenAL Soft. "
                      "Remove cmake/PatchOpenAL.cmake if this version no longer needs it.")
endif()
string(REPLACE "${OLD_TEXT}" "${NEW_TEXT}" CONTENT "${CONTENT}")
file(WRITE "${FILE_NAME}" "${CONTENT}")
