/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    player_start_test.cpp
 * Purpose: Tests of where the player begins a level.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/player_start.hpp"

#include <doctest/doctest.h>

TEST_CASE("the player begins at the placement of the class Player")
{
    amber::toolkit::SLevelStructure structure;
    CHECK_FALSE(amber::GetPlayerStart(structure));
    structure.vecPlacements.emplace_back().strClass = "Player Settings";
    CHECK_FALSE(amber::GetPlayerStart(structure));

    // As in the level lab, with the camera of its scene file.
    amber::toolkit::SLevelPlacement& player = structure.vecPlacements.emplace_back();
    player.strClass = "Player";
    player.placement.position = {992.678F, 1238.049F, 49.043F};
    player.placement.rotation = {0.0F, 0.0F, -0.855F};
    const auto camera = amber::GetPlayerStart(structure);
    REQUIRE(camera);
    CHECK(camera->position.flX - 992.678F == doctest::Approx(0.098F).epsilon(0.01));
    CHECK(camera->position.flY - 1238.049F == doctest::Approx(0.085F).epsilon(0.01));
    CHECK(camera->position.flZ - 49.043F == doctest::Approx(0.6F).epsilon(0.01));
    CHECK(camera->flYaw == -0.855F);
    CHECK(camera->flPitch == 0.0F);
}
