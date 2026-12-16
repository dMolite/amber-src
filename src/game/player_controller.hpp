/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    player_controller.hpp
 * Purpose: Moves the player over the ground: walking, running, jumping and
 *          falling. Knows nothing about objects yet.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"
#include "world/ground.hpp"

namespace amber
{

// Lengths in world units, times in seconds. Apart from the eye height these are
// our own estimates, not measured in the original game.
struct SPlayerSettings
{
    // The original game shows a position of the player which lies this high above
    // the ground, see docs/formats/terrain.md. That the eyes are there is our
    // interpretation.
    float flEyeHeight = 1.45F;
    float flWalkSpeed = 3.0F;
    float flRunSpeed = 6.0F;
    // Upward speed at the start of a jump.
    float flJumpSpeed = 4.0F;
    float flGravity = 9.81F;
    // Steepest ground the player gets up, as rise per length. 1 is 45 degrees.
    float flMaxSlope = 1.0F;
    // Ground which falls away by up to this within one step is followed, a
    // deeper drop makes the player fall.
    float flMaxStepDown = 0.3F;
};

// What the player wants to do during one step.
struct SPlayerCommand
{
    // From -1 to 1. Together they are cut to a length of 1.
    float flForward = 0.0F;
    float flRight = 0.0F;
    // Angle around Z of the view direction, 0 looks along Y.
    float flYaw = 0.0F;
    bool bRun = false;
    // True in the one step in which the jump is asked for.
    bool bJump = false;
};

class CPlayerController
{
public:
    explicit CPlayerController(const SPlayerSettings& settings = {});

    // Stands the player on the ground at a point. Returns false where there is no
    // ground, and changes nothing then.
    bool Spawn(const IGround& ground, float flX, float flY);

    // One step of the simulation. In the air the player keeps the horizontal
    // speed of the jump or fall. The player never leaves the area of the ground.
    void Step(const SPlayerCommand& command, const IGround& ground, float flSeconds);

    SVector3 GetFeetPosition() const
    {
        return m_feet;
    }

    SVector3 GetEyePosition() const
    {
        return m_feet + SVector3{0.0F, 0.0F, m_settings.flEyeHeight};
    }

    bool IsOnGround() const
    {
        return m_bOnGround;
    }

private:
    // Moves horizontally as far as the ground allows, sliding along what is in
    // the way.
    void Move(const IGround& ground, float flX, float flY);
    // Moves to the point if the player may go there.
    bool TryMove(const IGround& ground, float flX, float flY);

    SPlayerSettings m_settings;
    SVector3 m_feet = {0.0F, 0.0F, 0.0F};
    // Speed, the horizontal part is kept while in the air.
    SVector3 m_velocity = {0.0F, 0.0F, 0.0F};
    bool m_bOnGround = false;
};

} // namespace amber
