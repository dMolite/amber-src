/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    paths.cpp
 * Purpose: Folders of the programs through SDL, see paths.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/paths.hpp"

#include <SDL3/SDL.h>

namespace amber
{

std::string GetBaseDirectory()
{
    // The string is owned by SDL and must not be freed.
    const char* szPath = SDL_GetBasePath();
    return szPath != nullptr ? std::string(szPath) : std::string();
}

} // namespace amber
