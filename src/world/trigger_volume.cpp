/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_volume.cpp
 * Purpose: The space of a location trigger, see trigger_volume.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/trigger_volume.hpp"

#include "math/matrix.hpp"
#include "math/placement.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace amber
{

namespace
{

constexpr float OUTSIDE = std::numeric_limits<float>::infinity();

// How far flValue is on the way from the middle of a side to its end.
float GetSideShare(float flValue, float flMinimum, float flMaximum)
{
    const float flHalf = (flMaximum - flMinimum) * 0.5F;
    const float flDistance = std::abs(flValue - (flMinimum + flMaximum) * 0.5F);
    return flHalf > 0.0F ? flDistance / flHalf : OUTSIDE;
}

} // namespace

float GetEdgeShare(const STriggerVolume& volume, const SVector3& point)
{
    if (volume.flScale <= 0.0F)
    {
        return OUTSIDE;
    }
    const SVector3 offset = point - volume.position;
    if (volume.eShape == toolkit::ETriggerVolume::SPHERE)
    {
        return Length(offset) / volume.flScale;
    }

    // Back into the space of the model: the axes of the rotation are at right
    // angles, so the products with them undo it.
    const SMatrix4 rotation = PlacementMatrix({}, volume.rotation, 1.0F, ROTATION_CONVENTIONS[0]);
    const float flInverse = 1.0F / volume.flScale;
    const float flX = Dot(offset, TransformDirection(rotation, {1.0F, 0.0F, 0.0F})) * flInverse;
    const float flY = Dot(offset, TransformDirection(rotation, {0.0F, 1.0F, 0.0F})) * flInverse;
    const float flZ = Dot(offset, TransformDirection(rotation, {0.0F, 0.0F, 1.0F})) * flInverse;
    return std::max({GetSideShare(flX, volume.box.minimum.flX, volume.box.maximum.flX),
                     GetSideShare(flY, volume.box.minimum.flY, volume.box.maximum.flY),
                     GetSideShare(flZ, volume.box.minimum.flZ, volume.box.maximum.flZ)});
}

bool Contains(const STriggerVolume& volume, const SVector3& point)
{
    return GetEdgeShare(volume, point) <= 1.0F;
}

} // namespace amber
