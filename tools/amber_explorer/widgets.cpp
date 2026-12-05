/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    widgets.cpp
 * Purpose: The shared controls of the explorer, see widgets.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "widgets.hpp"

#include "theme.hpp"

namespace amber::explorer
{

bool ToggleButton(const char* szLabel, bool& bOn, const ImVec4& colour)
{
    ImGui::PushStyleColor(ImGuiCol_Text, bOn ? colour : palette::TEXT_DISABLED);
    ImGui::PushStyleColor(ImGuiCol_Button, bOn ? palette::WOOD_RAISED : ImVec4(0.0F, 0.0F, 0.0F, 0.0F));
    const bool bClicked = ImGui::SmallButton(szLabel);
    ImGui::PopStyleColor(2);
    if (bClicked)
    {
        bOn = !bOn;
    }
    return bClicked;
}

} // namespace amber::explorer
