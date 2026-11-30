/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    player_controller.cpp
 * Purpose: Movement of the player on a ground given by its heights.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "game/player_controller.hpp"

#include <algorithm>
#include <cmath>

namespace amber
{

namespace
{

// Distance to both sides at which the slope of the ground is measured.
constexpr float SLOPE_SAMPLE = 0.1F;
// Rises below this count as level.
constexpr float LEVEL_RISE = 1e-4F;

// How much the ground at a point rises per length, along X and Y. A side without
// ground counts as level with the point.
SVector2 Gradient(const IGround& ground, float flX, float flY)
{
    const float flHere = ground.Find(flX, flY).value_or(0.0F);
    const auto At = [&](float flStepX, float flStepY)
    { return ground.Find(flX + flStepX, flY + flStepY).value_or(flHere); };
    return {(At(SLOPE_SAMPLE, 0.0F) - At(-SLOPE_SAMPLE, 0.0F)) / (2.0F * SLOPE_SAMPLE),
            (At(0.0F, SLOPE_SAMPLE) - At(0.0F, -SLOPE_SAMPLE)) / (2.0F * SLOPE_SAMPLE)};
}

} // namespace

CPlayerController::CPlayerController(const SPlayerSettings& settings) : m_settings(settings)
{
}

bool CPlayerController::Spawn(const IGround& ground, float flX, float flY)
{
    const auto height = ground.Find(flX, flY);
    if (!height)
    {
        return false;
    }
    m_feet = {flX, flY, *height};
    m_velocity = {0.0F, 0.0F, 0.0F};
    m_bOnGround = true;
    return true;
}

void CPlayerController::Step(const SPlayerCommand& command, const IGround& ground, float flSeconds)
{
    if (m_bOnGround)
    {
        const float flLength = std::max(std::hypot(command.flForward, command.flRight), 1.0F);
        const float flSpeed = (command.bRun ? m_settings.flRunSpeed : m_settings.flWalkSpeed) / flLength;
        const float flSin = std::sin(command.flYaw);
        const float flCos = std::cos(command.flYaw);
        m_velocity = {(-flSin * command.flForward + flCos * command.flRight) * flSpeed,
                      (flCos * command.flForward + flSin * command.flRight) * flSpeed, 0.0F};

        // Not from ground which is too steep to get up, or jumps would climb it.
        const SVector2 slope = Gradient(ground, m_feet.flX, m_feet.flY);
        if (command.bJump && std::hypot(slope.flX, slope.flY) <= m_settings.flMaxSlope)
        {
            m_velocity.flZ = m_settings.flJumpSpeed;
            m_bOnGround = false;
        }
    }

    Move(ground, m_velocity.flX * flSeconds, m_velocity.flY * flSeconds);

    const float flGround = ground.Find(m_feet.flX, m_feet.flY).value_or(m_feet.flZ);
    if (m_bOnGround)
    {
        if (m_feet.flZ - flGround <= m_settings.flMaxStepDown)
        {
            m_feet.flZ = flGround;
            return;
        }
        m_bOnGround = false;
    }
    m_velocity.flZ -= m_settings.flGravity * flSeconds;
    m_feet.flZ += m_velocity.flZ * flSeconds;
    if (m_feet.flZ <= flGround)
    {
        m_feet.flZ = flGround;
        m_velocity.flZ = 0.0F;
        m_bOnGround = true;
    }
}

void CPlayerController::Move(const IGround& ground, float flX, float flY)
{
    if ((flX == 0.0F && flY == 0.0F) || TryMove(ground, m_feet.flX + flX, m_feet.flY + flY))
    {
        return;
    }
    // Too steep: what is left without the part which leads up the slope.
    const SVector2 slope = Gradient(ground, m_feet.flX + flX, m_feet.flY + flY);
    const float flSquare = slope.flX * slope.flX + slope.flY * slope.flY;
    if (flSquare > 0.0F)
    {
        const float flUp = std::max(flX * slope.flX + flY * slope.flY, 0.0F) / flSquare;
        const float flAlongX = flX - slope.flX * flUp;
        const float flAlongY = flY - slope.flY * flUp;
        // On curved ground the way along the slope may still lead up, so it is
        // turned further down the slope until it is free.
        const float flBackLength = std::hypot(flAlongX, flAlongY) / std::sqrt(flSquare);
        for (const float flBack : {0.0F, 0.25F, 1.0F})
        {
            const float flDown = flBackLength * flBack;
            if (TryMove(ground, m_feet.flX + flAlongX - slope.flX * flDown, m_feet.flY + flAlongY - slope.flY * flDown))
            {
                return;
            }
        }
    }
    // At the border of the area one of the two directions may remain.
    if (!TryMove(ground, m_feet.flX + flX, m_feet.flY))
    {
        TryMove(ground, m_feet.flX, m_feet.flY + flY);
    }
}

bool CPlayerController::TryMove(const IGround& ground, float flX, float flY)
{
    const auto height = ground.Find(flX, flY);
    if (!height)
    {
        return false;
    }
    if (*height - m_feet.flZ > LEVEL_RISE)
    {
        const SVector2 slope = Gradient(ground, flX, flY);
        if (std::hypot(slope.flX, slope.flY) > m_settings.flMaxSlope)
        {
            return false;
        }
    }
    m_feet.flX = flX;
    m_feet.flY = flY;
    return true;
}

} // namespace amber
