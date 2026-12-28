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
#include "world/player_start.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>

namespace amber
{

namespace
{

constexpr float OUTSIDE = std::numeric_limits<float>::infinity();

// Around and from pole to pole.
constexpr std::uint32_t SPHERE_SEGMENTS = 32;
constexpr std::uint32_t SPHERE_RINGS = 16;

// How far flDistance is on the way from the middle of a side to its end.
float GetSideShare(float flDistance, float flHalf)
{
    return flHalf > 0.0F ? flDistance / flHalf : OUTSIDE;
}

SVector3 GetHalfSize(const SBox& box)
{
    return (box.maximum - box.minimum) * 0.5F;
}

// How far the point is from the middle of the box along each of its axes, in
// units of the model.
SVector3 GetBoxOffset(const STriggerVolume& volume, const SVector3& point)
{
    // Back into the space of the model: the axes of the rotation are at right
    // angles, so the products with them undo it.
    const SMatrix4 rotation = PlacementMatrix({}, volume.rotation, 1.0F, ROTATION_CONVENTIONS[0]);
    const SVector3 offset = (point - volume.position) * (1.0F / volume.flScale);
    const SVector3 middle = (volume.box.minimum + volume.box.maximum) * 0.5F;
    return {std::abs(Dot(offset, TransformDirection(rotation, {1.0F, 0.0F, 0.0F})) - middle.flX),
            std::abs(Dot(offset, TransformDirection(rotation, {0.0F, 1.0F, 0.0F})) - middle.flY),
            std::abs(Dot(offset, TransformDirection(rotation, {0.0F, 0.0F, 1.0F})) - middle.flZ)};
}

SMesh BuildSphere()
{
    const auto Point = [](std::uint32_t uSegment, std::uint32_t uRing)
    {
        const float flAround = 2.0F * std::numbers::pi_v<float> * static_cast<float>(uSegment) / SPHERE_SEGMENTS;
        const float flDown = std::numbers::pi_v<float> * static_cast<float>(uRing) / SPHERE_RINGS;
        const SVector3 point = {std::sin(flDown) * std::cos(flAround), std::sin(flDown) * std::sin(flAround),
                                std::cos(flDown)};
        return SMeshVertex{.position = point, .normal = point, .textureCoordinate = {0.0F, 0.0F}};
    };
    SMesh sphere;
    for (std::uint32_t uRing = 0; uRing < SPHERE_RINGS; ++uRing)
    {
        for (std::uint32_t uSegment = 0; uSegment < SPHERE_SEGMENTS; ++uSegment)
        {
            const SMeshVertex above = Point(uSegment, uRing);
            const SMeshVertex below = Point(uSegment, uRing + 1);
            const SMeshVertex aboveNext = Point(uSegment + 1, uRing);
            const SMeshVertex belowNext = Point(uSegment + 1, uRing + 1);
            // At the poles one of the two triangles has no area.
            if (uRing > 0)
            {
                sphere.vecVertices.insert(sphere.vecVertices.end(), {above, below, aboveNext});
            }
            if (uRing + 1 < SPHERE_RINGS)
            {
                sphere.vecVertices.insert(sphere.vecVertices.end(), {aboveNext, below, belowNext});
            }
        }
    }
    sphere.vecParts.push_back({.uMaterialSlot = 0, .uFirstVertex = 0, .uVertexCount = sphere.vecVertices.size()});
    return sphere;
}

} // namespace

STriggerPlayer GetTriggerPlayer(const SVector3& eyes)
{
    return {.position = eyes - SVector3{0.0F, 0.0F, EYES_ABOVE_PLAYER}};
}

float GetEdgeShare(const STriggerVolume& volume, const SVector3& point)
{
    if (volume.flScale <= 0.0F)
    {
        return OUTSIDE;
    }
    if (volume.eShape == toolkit::ETriggerVolume::SPHERE)
    {
        return Length(point - volume.position) / volume.flScale;
    }
    const SVector3 offset = GetBoxOffset(volume, point);
    const SVector3 half = GetHalfSize(volume.box);
    return std::max(
        {GetSideShare(offset.flX, half.flX), GetSideShare(offset.flY, half.flY), GetSideShare(offset.flZ, half.flZ)});
}

float GetEdgeDistance(const STriggerVolume& volume, const SVector3& point)
{
    if (volume.flScale <= 0.0F)
    {
        return OUTSIDE;
    }
    if (volume.eShape == toolkit::ETriggerVolume::SPHERE)
    {
        return Length(point - volume.position) - volume.flScale;
    }
    const SVector3 beyond = GetBoxOffset(volume, point) - GetHalfSize(volume.box);
    const SVector3 outside = {std::max(beyond.flX, 0.0F), std::max(beyond.flY, 0.0F), std::max(beyond.flZ, 0.0F)};
    const float flInside = std::min(std::max({beyond.flX, beyond.flY, beyond.flZ}), 0.0F);
    return (Length(outside) + flInside) * volume.flScale;
}

bool Contains(const STriggerVolume& volume, const SVector3& point)
{
    return GetEdgeShare(volume, point) <= 1.0F;
}

bool IsInside(const STriggerVolume& volume, const STriggerPlayer& player)
{
    return volume.bWholeBody ? GetPlayerDistance(volume, player) <= 0.0F : Contains(volume, player.position);
}

float GetPlayerDistance(const STriggerVolume& volume, const STriggerPlayer& player)
{
    return GetEdgeDistance(volume, player.position) - (volume.bWholeBody ? player.flRadius : 0.0F);
}

std::optional<STriggerVolume> GetTriggerVolume(const SLevelPlacement& placement, const SLevelModel& model)
{
    if (!placement.volume)
    {
        return std::nullopt;
    }
    return STriggerVolume{.eShape = *placement.volume,
                          .position = placement.position,
                          .rotation = placement.rotation,
                          .flScale = placement.flScale,
                          .box = ComputeBox(model.mesh.vecVertices),
                          .bWholeBody = placement.bWholeBody};
}

void UseSphereModels(SLevel& level)
{
    const std::size_t uSphere = level.vecModels.size();
    bool bUsed = false;
    for (SLevelPlacement& placement : level.vecPlacements)
    {
        if (placement.volume == toolkit::ETriggerVolume::SPHERE)
        {
            placement.uModel = uSphere;
            bUsed = true;
        }
    }
    if (bUsed)
    {
        level.vecModels.push_back(
            {.strName = "trigger sphere", .mesh = BuildSphere(), .vecSlots = {}, .bHasMapping = false});
    }
}

} // namespace amber
