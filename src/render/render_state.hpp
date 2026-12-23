/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    render_state.hpp
 * Purpose: How triangles are drawn (depth, blending, wireframe, offset), set
 *          as a whole before every draw call, so that none relies on what the
 *          call before left behind; and clearing and filling the picture that
 *          is drawn into.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"

namespace amber
{

enum class EBlend
{
    // The new color replaces the old one.
    NONE,
    // Mixed by the opacity of the new color.
    ALPHA,
    // Mixed the same way, and the opacities add up like layers of paint, so
    // that the picture can later be laid over another one. Its colors are then
    // multiplied by its opacity.
    LAYERS,
};

// The defaults draw filled, without depth and without blending.
struct SRenderState
{
    // Hides what lies behind what was drawn before.
    bool bDepthTest = false;
    // Hides what is drawn later behind this.
    bool bDepthWrite = true;
    EBlend eBlend = EBlend::NONE;
    // Only the edges of the triangles.
    bool bWireframe = false;
    // Moves the depth of triangles, filled or their edges, by flOffsetSlope times their slope
    // plus flOffsetSteps steps of the depth buffer; negative is nearer.
    bool bDepthOffset = false;
    float flOffsetSlope = 0.0F;
    float flOffsetSteps = 0.0F;
};

void ApplyRenderState(const SRenderState& state);

// Draws into the whole picture of iWidth x iHeight pixels from now on and
// fills it with color; the depth is emptied as well.
void ClearPicture(int iWidth, int iHeight, const SVector3& color);

// Fills a rectangle of the picture with color and leaves the depth as it is.
// iX and iY are its lower left corner in pixels from the lower left corner of
// the picture.
void FillRectangle(int iX, int iY, int iWidth, int iHeight, const SVector3& color);

} // namespace amber
