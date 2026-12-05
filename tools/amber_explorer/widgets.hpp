/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    widgets.hpp
 * Purpose: Small controls that several panels of the explorer share.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <imgui.h>

namespace amber::explorer
{

// A small button that switches bOn when clicked, for filters. While on it is
// filled and its text has the given colour, while off only grey text shows.
// Returns true when it was clicked.
bool ToggleButton(const char* szLabel, bool& bOn, const ImVec4& colour);

} // namespace amber::explorer
