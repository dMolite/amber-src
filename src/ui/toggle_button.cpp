/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    toggle_button.cpp
 * Purpose: A button that shows whether something is on.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/toggle_button.hpp"

#include "ui/theme.hpp"

namespace amber::ui
{

bool ToggleButton(const char* szLabel, bool& bOn, const ImVec4& color)
{
    ImGui::PushStyleColor(ImGuiCol_Text, bOn ? color : palette::TEXT_DISABLED);
    ImGui::PushStyleColor(ImGuiCol_Button, bOn ? palette::WOOD_RAISED : ImVec4(0.0F, 0.0F, 0.0F, 0.0F));
    const bool bClicked = ImGui::SmallButton(szLabel);
    ImGui::PopStyleColor(2);
    if (bClicked)
    {
        bOn = !bOn;
    }
    return bClicked;
}

} // namespace amber::ui
