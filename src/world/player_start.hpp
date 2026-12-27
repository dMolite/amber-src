/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    player_start.hpp
 * Purpose: Finds where the player begins a level.
 * Source:  Our own comparison of the levels with their scene files, see
 *          docs/formats/scene.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/level_structure.hpp"
#include "world/camera.hpp"

#include <optional>

namespace amber
{

// How far the eyes lie above the position of the player.
constexpr float EYES_ABOVE_PLAYER = 0.6F;

// The view of the player at the start of the level, level with the horizon: at
// the placement of the class "Player". Nothing without one.
std::optional<SFlyCamera> GetPlayerStart(const toolkit::SLevelStructure& structure);

} // namespace amber
