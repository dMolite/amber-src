/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    overlay_text.cpp
 * Purpose: Drawing of the text, see overlay_text.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/overlay_text.hpp"

#include <algorithm>

namespace amber::ui
{

namespace
{

// As parts of the height of the picture, measured in recordings of the game.
constexpr float LINE_HEIGHT = 1.0F / 15.0F;
constexpr float TOP = 0.017F;
constexpr float SHADOW = 1.0F / 360.0F;
// The most that a line takes of the width of a picture of 4:3.
constexpr float LINE_WIDTH = 0.9F;
constexpr float ASPECT = 4.0F / 3.0F;

constexpr ImU32 COLOR = IM_COL32(255, 255, 255, 255);
constexpr ImU32 SHADOW_COLOR = IM_COL32(0, 0, 0, 160);

} // namespace

void DrawOverlayText(ImDrawList& drawList, const ImVec2& position, const ImVec2& size, std::string_view strText)
{
    ImFont* pFont = ImGui::GetFont();
    const float flFontSize = size.y * LINE_HEIGHT;
    if (flFontSize < 1.0F)
    {
        return;
    }
    const float flMaxWidth = LINE_WIDTH * std::min(size.x, size.y * ASPECT);
    const float flShadow = std::max(size.y * SHADOW, 1.0F);
    float flY = position.y + (size.y * TOP);
    const char* pLine = strText.data();
    const char* pEnd = pLine + strText.size();
    while (pLine < pEnd)
    {
        const char* pLineEnd = std::max(pFont->CalcWordWrapPosition(flFontSize, pLine, pEnd, flMaxWidth), pLine + 1);
        const float flWidth = pFont->CalcTextSizeA(flFontSize, size.x, 0.0F, pLine, pLineEnd).x;
        const float flX = position.x + ((size.x - flWidth) / 2.0F);
        drawList.AddText(pFont, flFontSize, ImVec2(flX + flShadow, flY + flShadow), SHADOW_COLOR, pLine, pLineEnd);
        drawList.AddText(pFont, flFontSize, ImVec2(flX, flY), COLOR, pLine, pLineEnd);
        flY += flFontSize;
        pLine = std::find_if(pLineEnd, pEnd, [](char cCharacter) { return cCharacter != ' ' && cCharacter != '\n'; });
    }
}

} // namespace amber::ui
