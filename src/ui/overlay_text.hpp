/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    overlay_text.hpp
 * Purpose: The texts, subtitles and hints that a level shows over the picture.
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

// The same at the bottom of the picture, for what is spoken; more lines go
// upwards.
void DrawSubtitle(ImDrawList& drawList, const ImVec2& position, const ImVec2& size, std::string_view strText);

// Darkens the picture and draws strText (UTF-8) in its middle with a button
// below, as the original game shows its hints. Lies below the other windows of
// Dear ImGui. Returns whether the button was pressed or Enter.
bool DrawHint(const ImVec2& position, const ImVec2& size, std::string_view strText);

} // namespace amber::ui
