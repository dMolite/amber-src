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
#include "world/level.hpp"
#include "world/mesh_data.hpp"

#include <optional>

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

// Meters from the point to the edge, negative inside.
float GetEdgeDistance(const STriggerVolume& volume, const SVector3& point);

// Which point of the player the game tests: see trigger_states.hpp.
bool Contains(const STriggerVolume& volume, const SVector3& point);

// The volume of a placement that shows model; nothing if it has none.
std::optional<STriggerVolume> GetTriggerVolume(const SLevelPlacement& placement, const SLevelModel& model);

// Shows the triggers that react in a sphere as one: their placements get a
// model of radius 1, which is added to the level, as their scale is the
// radius. Their own models are only roughly round.
void UseSphereModels(SLevel& level);

} // namespace amber
