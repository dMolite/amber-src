/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    version.cpp
 * Purpose: The version of the program, see version.hpp. The only source file
 *          that reads git_version.h, so a new commit compiles only this file
 *          again. Not part of a library: AMBER_VERSION differs per program.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/version.hpp"

#include "git_version.h"

namespace amber
{

const char* GetVersionText()
{
    return AMBER_VERSION AMBER_GIT_SUFFIX;
}

} // namespace amber
