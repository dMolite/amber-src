/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    overlay_text.hpp
 * Purpose: The text that a level shows over the picture.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <imgui.h>

#include <string_view>

namespace amber::ui
{

// Draws strText (UTF-8) white at the top of the picture, in the middle, as the
// original game does; a long one takes several lines. On a wide picture it is as
// wide as on one of 4:3.
void DrawOverlayText(ImDrawList& drawList, const ImVec2& position, const ImVec2& size, std::string_view strText);

} // namespace amber::ui
