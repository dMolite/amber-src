/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_volume.hpp
 * Purpose: The space in which a location trigger reacts, and how far a point
 *          is from its center.
 * Source:  docs/formats/triggers.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"
#include "toolkit/level_triggers.hpp"
#include "world/mesh_data.hpp"

namespace amber
{

struct STriggerVolume
{
    toolkit::ETriggerVolume eShape = toolkit::ETriggerVolume::SPHERE;
    // Of the placement of the trigger; the center of a sphere.
    SVector3 position{};
    // Angles around X, Y and Z in radians.
    SVector3 rotation{};
    // The radius of a sphere.
    float flScale = 0.0F;
    // Around the points of the model, before it is scaled, turned and moved.
    // Not used for a sphere.
    SBox box{};
};

// How far the point is on the way from the center to the edge: 0 at the
// center, 1 at the edge, more outside. A volume without a size has no inside.
float GetEdgeShare(const STriggerVolume& volume, const SVector3& point);

// The game tests the eyes of the player, not the feet.
bool Contains(const STriggerVolume& volume, const SVector3& point);

} // namespace amber
