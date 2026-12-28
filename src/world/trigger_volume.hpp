/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_volume.hpp
 * Purpose: The space in which a location trigger reacts, how far a point is
 *          from its center, and whether the player is inside.
 * Source:  docs/formats/triggers.md, also for our own tests of the game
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
    // The size of the player counts, not only a point.
    bool bWholeBody = false;
};

// The player as location triggers see it.
struct STriggerPlayer
{
    // Below the eyes, about 0.85 above the ground.
    SVector3 position{};
    // How far the body reaches from there: the scale of the placement of the
    // player, the same in all levels. That it is a sphere is an assumption.
    float flRadius = 1.035F;
};

STriggerPlayer GetTriggerPlayer(const SVector3& eyes);

// How far the point is on the way from the center to the edge: 0 at the
// center, 1 at the edge, more outside. A volume without a size has no inside.
float GetEdgeShare(const STriggerVolume& volume, const SVector3& point);

// Meters from the point to the edge, negative inside.
float GetEdgeDistance(const STriggerVolume& volume, const SVector3& point);

bool Contains(const STriggerVolume& volume, const SVector3& point);

// Whether the volume notices the player.
bool IsInside(const STriggerVolume& volume, const STriggerPlayer& player);

// Meters the player has to move to be noticed, negative inside.
float GetPlayerDistance(const STriggerVolume& volume, const STriggerPlayer& player);

// The volume of a placement that shows model; nothing if it has none.
std::optional<STriggerVolume> GetTriggerVolume(const SLevelPlacement& placement, const SLevelModel& model);

// Shows the triggers that react in a sphere as one: their placements get a
// model of radius 1, which is added to the level, as their scale is the
// radius. Their own models are only roughly round.
void UseSphereModels(SLevel& level);

} // namespace amber
