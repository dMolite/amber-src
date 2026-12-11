/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    layout.hpp
 * Purpose: The panels of the explorer and their default arrangement: the list
 *          of entries on the left, the views as tabs in the middle, the
 *          properties on the right and the log at the bottom. The user may
 *          move, dock and stack the panels; Dear ImGui keeps that layout.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

namespace amber::explorer
{

// Window names of the panels. Dear ImGui stores the layout by these names, so
// they must not change.
namespace panel
{
constexpr const char* ENTRIES = "Entries";
constexpr const char* TEXTURES = "Textures";
constexpr const char* SOUNDS = "Sounds";
constexpr const char* START = "Start";
constexpr const char* TEXTURE = "Texture";
constexpr const char* MODEL = "Model";
constexpr const char* LEVEL = "Level";
constexpr const char* HEX = "Hex";
constexpr const char* PROPERTIES = "Properties";
constexpr const char* LOG = "Log";
} // namespace panel

// Which panels are shown. The View menu switches them.
struct SPanelVisibility
{
    bool bEntries = true;
    bool bTextures = true;
    bool bSounds = true;
    bool bStart = true;
    // Opened when a texture is chosen.
    bool bTexture = false;
    // Opened when an object or one of its parts is chosen.
    bool bModel = false;
    // Opened by the user from the View menu; loading a level takes a while.
    bool bLevel = false;
    // Opened by the user from the View menu when needed.
    bool bHex = false;
    bool bProperties = true;
    bool bLog = true;
};

// Covers the main window below the menu with the dock space. Builds the
// default arrangement when bReset is set or when the layout file holds none.
void DrawDockSpace(bool bReset);

// Call before Begin of a panel: when the layout file does not know the panel
// yet (it came with a later version), it joins szPanel as a tab instead of
// floating. Does nothing once the panel has a place.
void DockNextBeside(const char* szPanel);

// Makes the docked panel the front tab of its area without taking the keyboard
// focus, so that the arrow keys keep working in the list the user is in.
// Returns false if the panel is not docked yet.
bool ShowDockedTab(const char* szPanel);

} // namespace amber::explorer
