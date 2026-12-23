/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    help_windows.hpp
 * Purpose: The windows of the Help menu: Controls, Credits, System Info and
 *          About. Each is a modal window in the middle of the explorer that
 *          Close or Escape shuts.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

namespace amber
{
class CAudioDevice;
class CRenderContext;
} // namespace amber

namespace amber::explorer
{

enum class EHelpWindow
{
    NONE,
    CONTROLS,
    CREDITS,
    SYSTEM_INFO,
    ABOUT,
};

// Opens the window. Called at the level of the main window, where
// DrawHelpWindows draws it.
void OpenHelpWindow(EHelpWindow eWindow);

// Opens the page of the project on GitHub in the browser, where its new
// versions are.
void OpenProjectPage();

// The window of the Help menu that is open, if any. System Info asks
// renderContext about the graphics card and audio about the sound output.
void DrawHelpWindows(const CRenderContext& renderContext, const CAudioDevice& audio);

} // namespace amber::explorer
