/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    toggle_button.cpp
 * Purpose: Buttons that show whether something is on.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/toggle_button.hpp"

#include "ui/theme.hpp"

#include <imgui_internal.h>

namespace amber::ui
{

namespace
{

// The colors of the text and of the button, to be popped after it.
void PushButtonColors(bool bOn, const ImVec4& color)
{
    ImGui::PushStyleColor(ImGuiCol_Text, bOn ? color : palette::TEXT_DISABLED);
    ImGui::PushStyleColor(ImGuiCol_Button, bOn ? palette::WOOD_RAISED : ImVec4(0.0F, 0.0F, 0.0F, 0.0F));
}

} // namespace

bool ToggleButton(const char* szLabel, bool& bOn, const ImVec4& color)
{
    PushButtonColors(bOn, color);
    const bool bClicked = ImGui::SmallButton(szLabel);
    ImGui::PopStyleColor(2);
    if (bClicked)
    {
        bOn = !bOn;
    }
    return bClicked;
}

bool MenuButton(const char* szLabel, bool bOpen, const ImVec4& color)
{
    // As high as a small button, with the text at the left and the arrow in the
    // space behind it.
    PushButtonColors(bOpen, color);
    ImGui::PushStyleVarY(ImGuiStyleVar_FramePadding, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0F, 0.5F));
    const float flFontSize = ImGui::GetFontSize();
    const float flPadding = ImGui::GetStyle().FramePadding.x;
    const float flWidth = ImGui::CalcTextSize(szLabel).x + (2.0F * flPadding) + (flFontSize * MENU_ARROW_SIZE);
    const bool bClicked = ImGui::ButtonEx(szLabel, ImVec2(flWidth, 0.0F), ImGuiButtonFlags_AlignTextBaseLine);
    constexpr float ARROW_SCALE = 0.7F;
    // The square around the arrow, in the middle of the line.
    const ImVec2 corner(ImGui::GetItemRectMax().x - flPadding - (flFontSize * ARROW_SCALE),
                        ImGui::GetItemRectMin().y + (flFontSize * (1.0F - ARROW_SCALE) * 0.5F));
    ImGui::RenderArrow(ImGui::GetWindowDrawList(), corner, ImGui::GetColorU32(ImGuiCol_Text), ImGuiDir_Down,
                       ARROW_SCALE);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    return bClicked;
}

} // namespace amber::ui
