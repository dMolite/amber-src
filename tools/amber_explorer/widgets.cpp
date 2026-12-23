/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    widgets.cpp
 * Purpose: The shared controls of the explorer, see widgets.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "widgets.hpp"

namespace amber::explorer
{

void CToolbarRow::BeginGroup(const char* szId)
{
    // In a scope of its own, so the stored width meets no other ID.
    ImGui::PushID("toolbar row");
    m_groupId = ImGui::GetID(szId);
    ImGui::PopID();
    if (!m_bFirst)
    {
        const float flGap = ImGui::GetFontSize() * 2.0F;
        // Zero before the first frame, so the group then stays in the line.
        const float flWidth = ImGui::GetStateStorage()->GetFloat(m_groupId, 0.0F);
        const float flEnd = ImGui::GetItemRectMax().x + flGap + flWidth;
        if (flEnd < ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x)
        {
            ImGui::SameLine(0.0F, flGap);
        }
    }
    m_bFirst = false;
    ImGui::BeginGroup();
}

void CToolbarRow::EndGroup()
{
    ImGui::EndGroup();
    ImGui::GetStateStorage()->SetFloat(m_groupId, ImGui::GetItemRectSize().x);
}

void LinkIcon(const ImVec4& color)
{
    const float flHeight = ImGui::GetTextLineHeight();
    const float flRadius = flHeight * 0.25F;
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 size(flRadius * 5.0F, flHeight);
    const float flMiddle = corner.y + (flHeight * 0.5F);
    ImDrawList* pDrawList = ImGui::GetWindowDrawList();
    const ImU32 uColor = ImGui::GetColorU32(color);
    constexpr float THICKNESS = 1.5F;
    pDrawList->AddCircle(ImVec2(corner.x + (flRadius * 1.5F), flMiddle), flRadius, uColor, 0, THICKNESS);
    pDrawList->AddCircle(ImVec2(corner.x + (flRadius * 3.0F), flMiddle), flRadius, uColor, 0, THICKNESS);
    ImGui::Dummy(size);
}

} // namespace amber::explorer
