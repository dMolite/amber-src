/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    status_bar.hpp
 * Purpose: The status bar along the bottom of the explorer: the open file and
 *          its number of entries on the left, the version on the right.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <string>

namespace amber::explorer
{

// What the status bar shows.
struct SStatus
{
    // UTF-8 path of the open level, empty if none is open.
    std::string strPath;
    std::size_t uEntries = 0;
    // UTF-8 path of the open audio archive, empty if none is open.
    std::string strAudioPath;
    std::size_t uSounds = 0;
};

// Draws the bar along the bottom of the main window. Call before the dock
// space, so that the panels end above it.
void DrawStatusBar(const SStatus& status);

} // namespace amber::explorer
