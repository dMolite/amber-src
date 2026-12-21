/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    surface.hpp
 * Purpose: How a part of a mesh looks in the scene renderer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"

#include <cstddef>

namespace amber
{

constexpr std::size_t NO_TEXTURE = static_cast<std::size_t>(-1);

// Look of one part of a mesh in the textured view.
struct SSurface
{
    // Used if there is no texture, channels 0 to 1.
    SVector3 color;
    // Number returned by AddTexture, or NO_TEXTURE.
    std::size_t uTexture = NO_TEXTURE;
    // Below 1 the surface lets what lies behind it shine through. Only for
    // surfaces without a texture.
    float flOpacity = 1.0F;
    // The ground tiles of the renderer, where they have something, cover it in
    // the textured view, like paint.
    bool bGround = false;
};

} // namespace amber
