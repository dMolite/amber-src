/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    view_marker.cpp
 * Purpose: Marks the selected object in a 3D view, see view_marker.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/view_marker.hpp"

#include "ui/theme.hpp"

#include <algorithm>
#include <cmath>

namespace amber::ui
{

namespace
{

// The ring is never smaller than this many lines of text, so that a far
// object still stands out.
constexpr float MIN_RING_LINES = 1.2F;
// Room between the arrow and the edge of the view, in lines of text.
constexpr float EDGE_MARGIN_LINES = 1.5F;
// Seconds of one pulse of the outer ring.
constexpr double PULSE_SECONDS = 1.2;
constexpr float PULSE_GROWTH = 0.8F;
constexpr float RING_THICKNESS = 2.5F;
constexpr float OUTLINE_THICKNESS = 5.0F;
constexpr int RING_SEGMENTS = 48;
constexpr float LINK_THICKNESS = 2.0F;
constexpr float LINK_OUTLINE_THICKNESS = 4.0F;
// Radius of the dot at the end of a link, in lines of text.
constexpr float LINK_DOT_LINES = 0.25F;

ImVec2 ToScreen(const ImVec2& min, const ImVec2& size, float flX, float flY)
{
    return {min.x + ((flX + 1.0F) * 0.5F * size.x), min.y + ((1.0F - flY) * 0.5F * size.y)};
}

ImU32 WithAlpha(const ImVec4& color, float flAlpha)
{
    return ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, color.w * flAlpha));
}

void DrawLabel(ImDrawList& drawList, const ImVec2& position, const char* szLabel)
{
    const ImVec2 size = ImGui::CalcTextSize(szLabel);
    const float flPad = ImGui::GetFontSize() * 0.2F;
    drawList.AddRectFilled(ImVec2(position.x - flPad, position.y - flPad),
                           ImVec2(position.x + size.x + flPad, position.y + size.y + flPad),
                           WithAlpha(palette::WOOD_DEEP, 0.8F), flPad);
    drawList.AddText(position, ImGui::GetColorU32(palette::AMBER), szLabel);
}

void DrawRing(ImDrawList& drawList, const ImVec2& center, float flRadius, const char* szLabel)
{
    const float flLine = ImGui::GetFontSize();
    const float flRing = std::max(flRadius, flLine * MIN_RING_LINES);
    drawList.AddCircle(center, flRing, WithAlpha(palette::WOOD_DEEP, 0.9F), RING_SEGMENTS, OUTLINE_THICKNESS);
    drawList.AddCircle(center, flRing, ImGui::GetColorU32(palette::AMBER), RING_SEGMENTS, RING_THICKNESS);
    // A second ring grows and fades, which the eye catches in a busy picture.
    const auto flPhase = static_cast<float>(std::fmod(ImGui::GetTime(), PULSE_SECONDS) / PULSE_SECONDS);
    drawList.AddCircle(center, flRing * (1.0F + (PULSE_GROWTH * flPhase)), WithAlpha(palette::AMBER, 1.0F - flPhase),
                       RING_SEGMENTS, RING_THICKNESS);
    DrawLabel(drawList, ImVec2(center.x + flRing + (flLine * 0.4F), center.y - (flLine * 0.5F)), szLabel);
}

// A triangle at the edge of the view that points from its middle to the
// direction dx, dy (y downwards).
void DrawArrow(ImDrawList& drawList, const ImVec2& min, const ImVec2& size, float flDx, float flDy, const char* szLabel)
{
    const float flLength = std::hypot(flDx, flDy);
    if (flLength <= 0.0F)
    {
        // Straight behind: down.
        flDx = 0.0F;
        flDy = 1.0F;
    }
    else
    {
        flDx /= flLength;
        flDy /= flLength;
    }
    const float flLine = ImGui::GetFontSize();
    const float flMargin = flLine * EDGE_MARGIN_LINES;
    const ImVec2 middle(min.x + (size.x * 0.5F), min.y + (size.y * 0.5F));
    const float flHalfX = std::max(size.x * 0.5F - flMargin, 1.0F);
    const float flHalfY = std::max(size.y * 0.5F - flMargin, 1.0F);
    const float flReachX = flDx != 0.0F ? flHalfX / std::abs(flDx) : flHalfY * 1000.0F;
    const float flReachY = flDy != 0.0F ? flHalfY / std::abs(flDy) : flHalfX * 1000.0F;
    const float flReach = std::min(flReachX, flReachY);
    const ImVec2 tip(middle.x + (flDx * flReach), middle.y + (flDy * flReach));
    const ImVec2 back(tip.x - (flDx * flLine), tip.y - (flDy * flLine));
    const ImVec2 side(-flDy * flLine * 0.5F, flDx * flLine * 0.5F);
    const ImVec2 left(back.x + side.x, back.y + side.y);
    const ImVec2 right(back.x - side.x, back.y - side.y);
    drawList.AddTriangleFilled(tip, left, right, ImGui::GetColorU32(palette::AMBER));
    drawList.AddTriangle(tip, left, right, WithAlpha(palette::WOOD_DEEP, 0.9F), 2.0F);
    // The label goes towards the middle, so that it stays in the view.
    const ImVec2 textSize = ImGui::CalcTextSize(szLabel);
    const ImVec2 labelCenter(back.x - (flDx * (textSize.x * 0.5F + flLine * 0.5F)),
                             back.y - (flDy * (textSize.y * 0.5F + flLine * 0.5F)));
    DrawLabel(drawList, ImVec2(labelCenter.x - (textSize.x * 0.5F), labelCenter.y - (textSize.y * 0.5F)), szLabel);
}

} // namespace

void DrawViewMarker(ImDrawList& drawList, const ImVec2& min, const ImVec2& size, const SViewMark& mark)
{
    const ImVec2 max(min.x + size.x, min.y + size.y);
    drawList.PushClipRect(min, max, true);
    const ImVec2 center = ToScreen(min, size, mark.flX, mark.flY);
    const bool bInView = mark.bInFront && std::abs(mark.flX) <= 1.0F && std::abs(mark.flY) <= 1.0F;
    if (bInView)
    {
        if (mark.flDistance < RING_DISTANCE)
        {
            drawList.PopClipRect();
            return;
        }
        DrawRing(drawList, center, mark.flRadius * size.y * 0.5F, mark.szLabel);
    }
    else
    {
        // In front the direction is from the middle to the point, behind the
        // camera the given one; both with y downwards.
        DrawArrow(drawList, min, size, mark.flX * size.x, -mark.flY * size.y, mark.szLabel);
    }
    drawList.PopClipRect();
}

void DrawViewLink(ImDrawList& drawList, const ImVec2& min, const ImVec2& size, const SViewLink& link,
                  const ImVec4& color)
{
    const ImVec2 max(min.x + size.x, min.y + size.y);
    drawList.PushClipRect(min, max, true);
    const ImVec2 start = ToScreen(min, size, link.flX0, link.flY0);
    const ImVec2 end = ToScreen(min, size, link.flX1, link.flY1);
    const ImU32 uOutline = WithAlpha(palette::WOOD_DEEP, 0.8F);
    drawList.AddLine(start, end, uOutline, LINK_OUTLINE_THICKNESS);
    drawList.AddLine(start, end, ImGui::GetColorU32(color), LINK_THICKNESS);
    const float flDot = ImGui::GetFontSize() * LINK_DOT_LINES;
    drawList.AddCircleFilled(end, flDot + 1.5F, uOutline);
    drawList.AddCircleFilled(end, flDot, ImGui::GetColorU32(color));
    drawList.PopClipRect();
}

} // namespace amber::ui
