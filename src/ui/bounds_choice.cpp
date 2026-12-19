/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    bounds_choice.cpp
 * Purpose: The choice of the bounds drawn around the objects, see
 *          bounds_choice.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/bounds_choice.hpp"

#include "ui/theme.hpp"

#include <imgui.h>

namespace amber::ui
{

bool DrawBoundsChoice(EBoxView& eView)
{
    // Its own ID, as other choices beside it have an Off too.
    ImGui::PushID("bounds");
    int iView = static_cast<int>(eView);
    ImGui::TextColored(palette::TEXT_MUTED, "Bounds");
    ImGui::SameLine();
    ImGui::RadioButton("Off", &iView, static_cast<int>(EBoxView::OFF));
    ImGui::SetItemTooltip("No bounds (X steps through them)");
    ImGui::SameLine();
    ImGui::RadioButton("Box", &iView, static_cast<int>(EBoxView::COMPUTED));
    ImGui::SetItemTooltip("The box around the vertices of every model (X)");
    ImGui::SameLine();
    ImGui::RadioButton("Hull", &iView, static_cast<int>(EBoxView::HULL));
    ImGui::SetItemTooltip("The body the extra points of every model form in the game data; crosses where it is no "
                          "box (X)");
    ImGui::PopID();
    if (iView == static_cast<int>(eView))
    {
        return false;
    }
    eView = static_cast<EBoxView>(iView);
    return true;
}

} // namespace amber::ui
