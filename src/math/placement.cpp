/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    placement.cpp
 * Purpose: Building the matrices of placements.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "math/placement.hpp"

#include <cmath>

namespace amber
{

namespace
{

// Rotation around one of the main axes, following the right hand rule.
SMatrix4 AxisRotation(int iAxis, float flAngle)
{
    // The two axes the rotation moves, in cyclic order.
    const auto uFirst = static_cast<std::size_t>((iAxis + 1) % 3);
    const auto uSecond = static_cast<std::size_t>((iAxis + 2) % 3);

    SMatrix4 result;
    result.flValues[0] = 1.0F;
    result.flValues[5] = 1.0F;
    result.flValues[10] = 1.0F;
    result.flValues[15] = 1.0F;
    result.flValues[uFirst * 4 + uFirst] = std::cos(flAngle);
    result.flValues[uSecond * 4 + uSecond] = std::cos(flAngle);
    result.flValues[uFirst * 4 + uSecond] = std::sin(flAngle);
    result.flValues[uSecond * 4 + uFirst] = -std::sin(flAngle);
    return result;
}

} // namespace

SMatrix4 PlacementMatrix(const SVector3& position, const SVector3& rotation, float flScale,
                         const SRotationConvention& convention)
{
    const std::array<float, 3> flAngles = {rotation.flX, rotation.flY, rotation.flZ};

    SMatrix4 result;
    result.flValues[0] = flScale;
    result.flValues[5] = flScale;
    result.flValues[10] = flScale;
    result.flValues[15] = 1.0F;
    for (const int iAxis : convention.iAxes)
    {
        const float flAngle = convention.flSign * flAngles[static_cast<std::size_t>(iAxis)];
        result = Multiply(AxisRotation(iAxis, flAngle), result);
    }
    result.flValues[12] = position.flX;
    result.flValues[13] = position.flY;
    result.flValues[14] = position.flZ;
    return result;
}

} // namespace amber
