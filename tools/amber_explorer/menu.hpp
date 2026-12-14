/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    menu.hpp
 * Purpose: The main menu of the explorer and the windows it opens directly
 *          (About). The menu only reports what was chosen; the explorer acts.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "layout.hpp"

#include <string>
#include <vector>

namespace amber::explorer
{

// What the menu shows.
struct SMenuState
{
    // A level or an audio archive.
    bool bFileOpen = false;
    const std::vector<std::string>* pRecentFiles = nullptr;
    // The panels that the View menu switches on and off.
    SPanelVisibility* pPanels = nullptr;
};

// What the user chose in this frame, by menu or keyboard shortcut.
struct SMenuRequest
{
    bool bOpen = false;
    bool bClose = false;
    bool bQuit = false;
    bool bOptions = false;
    bool bClearRecent = false;
    bool bResetLayout = false;
    // A file of the recent list, empty if none was chosen.
    std::string strRecentFile;
};

SMenuRequest DrawMainMenuBar(const SMenuState& state);

// The About window, shown while it is open. DrawMainMenuBar opens it.
void DrawAboutWindow();

} // namespace amber::explorer
