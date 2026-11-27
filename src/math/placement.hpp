/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    placement.hpp
 * Purpose: The transformation that puts a model into the world, with the
 *          candidates for the order of its rotation angles.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/matrix.hpp"
#include "math/vector.hpp"

#include <array>
#include <cstddef>

namespace amber
{

// One way to read the three rotation angles of a placement.
struct SRotationConvention
{
    const char* szName;
    // Axes (0 = X, 1 = Y, 2 = Z) in the order their rotations apply to a point.
    std::array<int, 3> iAxes;
    // 1 for angles that turn counter-clockwise seen against the axis, else -1.
    float flSign;
};

// The first one is the one of the game, see docs/formats/region.md. The others
// stay for comparisons.
constexpr std::array<SRotationConvention, 12> ROTATION_CONVENTIONS = {{
    {"X Y Z", {0, 1, 2}, 1.0F},
    {"Y X Z", {1, 0, 2}, 1.0F},
    {"X Z Y", {0, 2, 1}, 1.0F},
    {"Z Y X", {2, 1, 0}, 1.0F},
    {"Y Z X", {1, 2, 0}, 1.0F},
    {"Z X Y", {2, 0, 1}, 1.0F},
    {"X Y Z inverted", {0, 1, 2}, -1.0F},
    {"Y X Z inverted", {1, 0, 2}, -1.0F},
    {"X Z Y inverted", {0, 2, 1}, -1.0F},
    {"Z Y X inverted", {2, 1, 0}, -1.0F},
    {"Y Z X inverted", {1, 2, 0}, -1.0F},
    {"Z X Y inverted", {2, 0, 1}, -1.0F},
}};

// Maps a model point to rotation * (flScale * point) + position. rotation holds
// the angles around X, Y and Z in radians.
SMatrix4 PlacementMatrix(const SVector3& position, const SVector3& rotation, float flScale,
                         const SRotationConvention& convention);

} // namespace amber
