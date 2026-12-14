/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    camera.cpp
 * Purpose: The cameras of the views, see camera.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/camera.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace amber
{

namespace
{

constexpr float VERTICAL_FOV = 0.8F;
// Below this radius a model counts as a point.
constexpr float MIN_RADIUS = 0.001F;

// Slow at the start and the end.
float Ease(float flT)
{
    return flT * flT * (3.0F - (2.0F * flT));
}

// The turn from flFrom to flTo the short way round, in radians.
float AngleStep(float flFrom, float flTo)
{
    constexpr float PI = std::numbers::pi_v<float>;
    return std::remainder(flTo - flFrom, 2.0F * PI);
}

} // namespace

void COrbitCamera::Turn(float flYaw, float flPitch)
{
    m_flYaw += flYaw;
    m_flPitch = std::clamp(m_flPitch + flPitch, -MAX_PITCH, MAX_PITCH);
}

void COrbitCamera::Zoom(float flFactor)
{
    m_flDistance = std::clamp(m_flDistance * flFactor, MIN_DISTANCE, MAX_DISTANCE);
}

SOrbitView COrbitCamera::GetView(const SBounds& bounds, float flAspect, float flAlpha) const
{
    const float flYaw = std::lerp(m_flPreviousYaw, m_flYaw, flAlpha);
    const float flRadius = std::max(bounds.flRadius, MIN_RADIUS);
    const float flDistance = m_flDistance * flRadius;
    const SVector3 toCamera = {std::cos(m_flPitch) * std::sin(flYaw), -std::cos(m_flPitch) * std::cos(flYaw),
                               std::sin(m_flPitch)};

    SOrbitView view;
    view.eye = bounds.center + toCamera * flDistance;
    const SMatrix4 lookAt = LookAt(view.eye, bounds.center, {0.0F, 0.0F, 1.0F});
    const SMatrix4 projection = Perspective(VERTICAL_FOV, flAspect, flRadius * 0.05F, flDistance + flRadius * 4.0F);
    view.viewProjection = Multiply(projection, lookAt);
    view.light = Normalize(toCamera + SVector3{0.0F, 0.0F, 0.5F});
    return view;
}

void SFlyCamera::Turn(float flYawStep, float flPitchStep)
{
    flYaw += flYawStep;
    flPitch = std::clamp(flPitch + flPitchStep, -MAX_PITCH, MAX_PITCH);
}

void SFlyCamera::Fly(float flForward, float flRight, float flUp, float flSeconds, bool bFast)
{
    const float flDistance = flMoveSpeed * flSeconds * (bFast ? FAST_FACTOR : 1.0F);
    position = position + GetForward() * (flForward * flDistance) + GetRight() * (flRight * flDistance) +
               SVector3{0.0F, 0.0F, flUp * flDistance};
}

SVector3 SFlyCamera::GetForward() const
{
    return {-std::sin(flYaw) * std::cos(flPitch), std::cos(flYaw) * std::cos(flPitch), std::sin(flPitch)};
}

SVector3 SFlyCamera::GetRight() const
{
    return {std::cos(flYaw), std::sin(flYaw), 0.0F};
}

void CCameraFlight::Start(const SFlyCamera& from, const SFlyCamera& to)
{
    m_from = from;
    m_to = to;
    m_flElapsed = 0.0F;
    m_bFlying = true;
}

void CCameraFlight::Update(float flSeconds, SFlyCamera& camera)
{
    if (!m_bFlying)
    {
        return;
    }
    m_flElapsed += flSeconds;
    const float flT = Ease(std::clamp(m_flElapsed / FLIGHT_SECONDS, 0.0F, 1.0F));
    camera.position = m_from.position + ((m_to.position - m_from.position) * flT);
    camera.flYaw = m_from.flYaw + (AngleStep(m_from.flYaw, m_to.flYaw) * flT);
    camera.flPitch = m_from.flPitch + ((m_to.flPitch - m_from.flPitch) * flT);
    if (m_flElapsed >= FLIGHT_SECONDS)
    {
        camera = m_to;
        m_bFlying = false;
    }
}

} // namespace amber
