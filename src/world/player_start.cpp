/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    player_start.cpp
 * Purpose: The start of the player, see player_start.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/player_start.hpp"

#include <algorithm>
#include <string_view>

namespace amber
{

namespace
{

constexpr std::string_view PLAYER_CLASS = "Player";
// How far the eyes lie in front of the position of the player.
constexpr float EYES_BEFORE_PLAYER = 0.13F;

} // namespace

std::optional<SFlyCamera> GetPlayerStart(const toolkit::SLevelStructure& structure)
{
    const auto player = std::ranges::find(structure.vecPlacements, PLAYER_CLASS, &toolkit::SLevelPlacement::strClass);
    if (player == structure.vecPlacements.end())
    {
        return std::nullopt;
    }
    SFlyCamera camera;
    // The player stands upright in all levels and is only turned around Z.
    camera.flYaw = player->placement.rotation.flZ;
    camera.flPitch = 0.0F;
    camera.position =
        player->placement.position + camera.GetForward() * EYES_BEFORE_PLAYER + SVector3{0.0F, 0.0F, EYES_ABOVE_PLAYER};
    return camera;
}

} // namespace amber
