/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    player_controller_test.cpp
 * Purpose: Tests of the movement of the player on made-up ground.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "game/player_controller.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace
{

constexpr float STEP = 1.0F / 60.0F;

// Ground over the square from -100 to 100 with the heights of a function.
class CTestGround : public amber::IGround
{
public:
    explicit CTestGround(std::function<float(float, float)> height) : m_height(std::move(height))
    {
    }

    std::optional<float> Find(float flX, float flY) const override
    {
        if (std::abs(flX) > 100.0F || std::abs(flY) > 100.0F)
        {
            return std::nullopt;
        }
        return m_height(flX, flY);
    }

private:
    std::function<float(float, float)> m_height;
};

void Run(amber::CPlayerController& player, const amber::IGround& ground, const amber::SPlayerCommand& command,
         int iSteps)
{
    for (int i = 0; i < iSteps; ++i)
    {
        player.Step(command, ground, STEP);
    }
}

amber::SPlayerCommand Forward()
{
    amber::SPlayerCommand command;
    command.flForward = 1.0F;
    return command;
}

} // namespace

TEST_CASE("the player only spawns on ground")
{
    const CTestGround ground([](float, float) { return 3.0F; });
    amber::CPlayerController player;
    CHECK_FALSE(player.Spawn(ground, 200.0F, 0.0F));
    REQUIRE(player.Spawn(ground, 1.0F, 2.0F));
    CHECK(player.IsOnGround());
    CHECK(player.GetFeetPosition().flZ == doctest::Approx(3.0F));
    CHECK(player.GetEyePosition().flZ == doctest::Approx(3.0F + amber::SPlayerSettings{}.flEyeHeight));
}

TEST_CASE("walking and running cover their speed in one second")
{
    const CTestGround ground([](float, float) { return 0.0F; });
    const amber::SPlayerSettings settings;
    amber::CPlayerController player(settings);
    REQUIRE(player.Spawn(ground, 0.0F, 0.0F));

    amber::SPlayerCommand command = Forward();
    Run(player, ground, command, 60);
    CHECK(player.GetFeetPosition().flX == doctest::Approx(0.0F));
    CHECK(player.GetFeetPosition().flY == doctest::Approx(settings.flWalkSpeed));

    // Diagonally the player is not faster.
    REQUIRE(player.Spawn(ground, 0.0F, 0.0F));
    command.flRight = 1.0F;
    command.bRun = true;
    Run(player, ground, command, 60);
    const amber::SVector3 feet = player.GetFeetPosition();
    CHECK(feet.flX > 0.0F);
    CHECK(std::hypot(feet.flX, feet.flY) == doctest::Approx(settings.flRunSpeed));
}

TEST_CASE("a jump reaches its height and ends on the ground")
{
    const CTestGround ground([](float, float) { return 0.0F; });
    const amber::SPlayerSettings settings;
    amber::CPlayerController player(settings);
    REQUIRE(player.Spawn(ground, 0.0F, 0.0F));

    amber::SPlayerCommand command;
    command.bJump = true;
    player.Step(command, ground, STEP);
    CHECK_FALSE(player.IsOnGround());

    command.bJump = false;
    float flHighest = 0.0F;
    for (int i = 0; i < 120; ++i)
    {
        player.Step(command, ground, STEP);
        flHighest = std::max(flHighest, player.GetFeetPosition().flZ);
    }
    const float flExpected = settings.flJumpSpeed * settings.flJumpSpeed / (2.0F * settings.flGravity);
    CHECK(flHighest == doctest::Approx(flExpected).epsilon(0.1));
    CHECK(player.IsOnGround());
    CHECK(player.GetFeetPosition().flZ == doctest::Approx(0.0F));
}

TEST_CASE("gentle slopes are followed up and down")
{
    const CTestGround ground([](float, float flY) { return 0.5F * flY; });
    amber::CPlayerController player;
    REQUIRE(player.Spawn(ground, 0.0F, 0.0F));

    amber::SPlayerCommand command = Forward();
    Run(player, ground, command, 60);
    CHECK(player.IsOnGround());
    CHECK(player.GetFeetPosition().flZ == doctest::Approx(0.5F * player.GetFeetPosition().flY));

    command.flForward = -1.0F;
    command.bRun = true;
    Run(player, ground, command, 60);
    CHECK(player.IsOnGround());
    CHECK(player.GetFeetPosition().flY < 0.0F);
    CHECK(player.GetFeetPosition().flZ == doctest::Approx(0.5F * player.GetFeetPosition().flY));
}

TEST_CASE("a steep slope stops the player, who slides along it")
{
    // Level up to y = 2, then twice as high as long.
    const CTestGround ground([](float, float flY) { return std::max(flY - 2.0F, 0.0F) * 2.0F; });
    amber::CPlayerController player;
    REQUIRE(player.Spawn(ground, 0.0F, 0.0F));

    amber::SPlayerCommand command = Forward();
    command.flRight = 1.0F;
    Run(player, ground, command, 120);
    CHECK(player.GetFeetPosition().flY < 2.1F);
    CHECK(player.GetFeetPosition().flX > 3.0F);

    // Jumping again and again does not climb it either.
    command.bJump = true;
    Run(player, ground, command, 600);
    CHECK(player.GetFeetPosition().flZ < 2.0F);
}

TEST_CASE("the player gets around a steep hill")
{
    // A cone of radius 3 around (0, 5), three times as high as wide.
    const CTestGround ground([](float flX, float flY)
                             { return std::max(3.0F - std::hypot(flX, flY - 5.0F), 0.0F) * 3.0F; });
    amber::CPlayerController player;
    REQUIRE(player.Spawn(ground, 0.5F, 0.0F));

    Run(player, ground, Forward(), 600);
    CHECK(player.GetFeetPosition().flY > 8.0F);
    CHECK(player.GetFeetPosition().flZ < 1.0F);
}

TEST_CASE("the player falls over a ledge")
{
    const CTestGround ground([](float, float flY) { return flY < 1.0F ? 5.0F : 0.0F; });
    amber::CPlayerController player;
    REQUIRE(player.Spawn(ground, 0.0F, 0.0F));

    bool bFell = false;
    for (int i = 0; i < 180; ++i)
    {
        player.Step(Forward(), ground, STEP);
        bFell = bFell || !player.IsOnGround();
    }
    CHECK(bFell);
    CHECK(player.IsOnGround());
    CHECK(player.GetFeetPosition().flZ == doctest::Approx(0.0F));
}

TEST_CASE("the player stays inside the area of the ground")
{
    const CTestGround ground([](float, float) { return 0.0F; });
    amber::CPlayerController player;
    REQUIRE(player.Spawn(ground, 0.0F, 99.0F));

    amber::SPlayerCommand command = Forward();
    command.flRight = 1.0F;
    Run(player, ground, command, 120);
    CHECK(player.GetFeetPosition().flY <= 100.0F);
    // Along the border the way goes on.
    CHECK(player.GetFeetPosition().flX > 3.0F);
}
