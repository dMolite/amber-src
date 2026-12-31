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
#include <string_view>
#include <vector>

namespace amber::ui
{

namespace
{

// The look of a text; the lengths are parts of the height of the picture,
// measured in recordings of the game.
struct STextStyle
{
    float flFontSize = 0.0F;
    // From one line to the next.
    float flLineHeight = 0.0F;
    float flTop = 0.0F;
    // The most that a line takes of the width of a picture of 4:3.
    float flLineWidth = 0.0F;
    // flTop is the distance of the last line from the bottom instead.
    bool bAtBottom = false;
};

constexpr STextStyle TEXT{
    .flFontSize = 1.0F / 15.0F, .flLineHeight = 1.0F / 15.0F, .flTop = 0.017F, .flLineWidth = 0.9F};
constexpr STextStyle SUBTITLE{.flFontSize = TEXT.flFontSize,
                              .flLineHeight = TEXT.flLineHeight,
                              .flTop = TEXT.flTop,
                              .flLineWidth = TEXT.flLineWidth,
                              .bAtBottom = true};
// Our font is narrower than that of the game, so it is larger than the lines.
constexpr STextStyle HINT{
    .flFontSize = 1.0F / 24.0F, .flLineHeight = 1.0F / 30.0F, .flTop = 0.307F, .flLineWidth = 0.45F};
constexpr float ASPECT = 4.0F / 3.0F;
constexpr float EDGE = 1.0F / 360.0F;

// The button of a hint: its middle, from the middle and the top of the picture.
constexpr ImVec2 BUTTON_MIDDLE(0.253F, 0.692F);
constexpr ImVec2 BUTTON_SIZE(0.128F, 0.086F);

constexpr ImU32 WHITE = IM_COL32(255, 255, 255, 255);
constexpr ImU32 SHADOW = IM_COL32(0, 0, 0, 160);
constexpr ImU32 GREEN = IM_COL32(40, 170, 60, 110);
// Halves the brightness.
constexpr ImU32 DIM = IM_COL32(0, 0, 0, 128);

// Calls draw(position, line, end) for each line of the text.
template <typename TDraw>
void LayOut(const STextStyle& style, const ImVec2& position, const ImVec2& size, std::string_view strText,
            const TDraw& draw)
{
    const float flFontSize = size.y * style.flFontSize;
    if (flFontSize < 1.0F)
    {
        return;
    }
    ImFont* pFont = ImGui::GetFont();
    const float flMaxWidth = style.flLineWidth * std::min(size.x, size.y * ASPECT);
    std::vector<std::string_view> vecLines;
    const char* pLine = strText.data();
    const char* pEnd = pLine + strText.size();
    while (pLine < pEnd)
    {
        const char* pLineEnd = std::max(pFont->CalcWordWrapPosition(flFontSize, pLine, pEnd, flMaxWidth), pLine + 1);
        vecLines.emplace_back(pLine, pLineEnd);
        pLine = std::find_if(pLineEnd, pEnd, [](char cCharacter) { return cCharacter != ' ' && cCharacter != '\n'; });
    }

    const float flLineHeight = size.y * style.flLineHeight;
    const float flMargin = size.y * style.flTop;
    float flY = position.y + flMargin;
    if (style.bAtBottom)
    {
        flY = position.y + size.y - flMargin - (static_cast<float>(vecLines.size()) * flLineHeight);
    }
    for (const std::string_view strLine : vecLines)
    {
        const char* pStart = strLine.data();
        const char* pStop = pStart + strLine.size();
        const float flWidth = pFont->CalcTextSizeA(flFontSize, size.x, 0.0F, pStart, pStop).x;
        draw(ImVec2(position.x + ((size.x - flWidth) / 2.0F), flY), pStart, pStop);
        flY += flLineHeight;
    }
}

// White with a shadow.
void DrawShadowed(const STextStyle& style, ImDrawList& drawList, const ImVec2& position, const ImVec2& size,
                  std::string_view strText)
{
    const float flFontSize = size.y * style.flFontSize;
    const float flShadow = std::max(size.y * EDGE, 1.0F);
    LayOut(style, position, size, strText,
           [&](const ImVec2& place, const char* pLine, const char* pEnd)
           {
               drawList.AddText(nullptr, flFontSize, ImVec2(place.x + flShadow, place.y + flShadow), SHADOW, pLine,
                                pEnd);
               drawList.AddText(nullptr, flFontSize, place, WHITE, pLine, pEnd);
           });
}

} // namespace

void DrawOverlayText(ImDrawList& drawList, const ImVec2& position, const ImVec2& size, std::string_view strText)
{
    DrawShadowed(TEXT, drawList, position, size, strText);
}

void DrawSubtitle(ImDrawList& drawList, const ImVec2& position, const ImVec2& size, std::string_view strText)
{
    DrawShadowed(SUBTITLE, drawList, position, size, strText);
}

bool DrawHint(const ImVec2& position, const ImVec2& size, std::string_view strText)
{
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0F, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::Begin("##hint", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar(2);
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.AddRectFilled(position, ImVec2(position.x + size.x, position.y + size.y), DIM);

    const float flFontSize = size.y * HINT.flFontSize;
    const float flEdge = std::max(size.y * EDGE, 1.0F);
    LayOut(HINT, position, size, strText,
           [&](const ImVec2& place, const char* pLine, const char* pEnd)
           {
               // The green edge goes around the letters.
               for (const float flX : {-flEdge, 0.0F, flEdge})
               {
                   for (const float flY : {-flEdge, 0.0F, flEdge})
                   {
                       drawList.AddText(nullptr, flFontSize, ImVec2(place.x + flX, place.y + flY), GREEN, pLine, pEnd);
                   }
               }
               drawList.AddText(nullptr, flFontSize, place, WHITE, pLine, pEnd);
           });

    const ImVec2 buttonSize(BUTTON_SIZE.x * size.y, BUTTON_SIZE.y * size.y);
    ImGui::SetCursorPos(ImVec2((size.x / 2.0F) + (BUTTON_MIDDLE.x * size.y) - (buttonSize.x / 2.0F),
                               (BUTTON_MIDDLE.y * size.y) - (buttonSize.y / 2.0F)));
    ImGui::PushFont(nullptr, std::max(size.y / 25.0F, 1.0F));
    bool bPressed = ImGui::Button("OK", buttonSize);
    ImGui::PopFont();
    ImGui::End();
    // Not while someone types into the console.
    bPressed = bPressed || (!ImGui::GetIO().WantTextInput && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
                                                              ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)));
    return bPressed;
}

} // namespace amber::ui
