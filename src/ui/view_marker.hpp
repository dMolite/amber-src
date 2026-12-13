/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    view_marker.hpp
 * Purpose: Marks the selected object in a 3D view drawn with Dear ImGui, so
 *          that it can be found from afar: a ring around it, or an arrow at
 *          the edge that points to it while it is out of view.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <imgui.h>

namespace amber::ui
{

// Where the object lies in the view at min of size: flX from -1 at the left
// to 1 at the right, flY from -1 at the bottom to 1 at the top, flRadius in
// halves of the height of the view. Without bInFront it is behind the
// camera, and flX and flY only give the direction to it. flDistance is how
// far it is from the camera in meters; nearer than RING_DISTANCE it is easy
// to see and gets no ring, only the arrow while it is out of view. szLabel,
// for example the distance, stands beside the mark.
struct SViewMark
{
    float flX = 0.0F;
    float flY = 0.0F;
    float flRadius = 0.0F;
    float flDistance = 0.0F;
    bool bInFront = false;
    const char* szLabel = "";
};

constexpr float RING_DISTANCE = 50.0F;

void DrawViewMarker(ImDrawList& drawList, const ImVec2& min, const ImVec2& size, const SViewMark& mark);

// A line in the view at min of size between two points in the units of
// SViewMark, both in front of the camera, for example from a trigger to what
// it names. The end gets a dot.
struct SViewLink
{
    float flX0 = 0.0F;
    float flY0 = 0.0F;
    float flX1 = 0.0F;
    float flY1 = 0.0F;
};

void DrawViewLink(ImDrawList& drawList, const ImVec2& min, const ImVec2& size, const SViewLink& link,
                  const ImVec4& color);

} // namespace amber::ui
