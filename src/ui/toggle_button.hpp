/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    toggle_button.hpp
 * Purpose: Buttons that show whether something is on.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <imgui.h>

namespace amber::ui
{

// A small button that switches bOn when clicked, for filters and windows. While
// on it is filled and its text has the given color, while off only grey text
// shows. Returns true when it was clicked.
bool ToggleButton(const char* szLabel, bool& bOn, const ImVec4& color);

// How much wider than its text a menu button is, times the size of the font.
constexpr float MENU_ARROW_SIZE = 0.9F;

// The same look with an arrow behind the text, for a button that opens a menu.
// bOpen says whether the menu is open. Returns true when it was clicked.
bool MenuButton(const char* szLabel, bool bOpen, const ImVec4& color);

} // namespace amber::ui
