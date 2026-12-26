/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    camera.cpp
 * Purpose: The cameras of the views, see camera.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/camera.hpp"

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
// A framed object fills this part of the height of the view.
constexpr float FRAME_PART = 0.5F;
// But the camera comes no nearer to its middle than this.
constexpr float MIN_FRAME_DISTANCE = 2.0F;
// Nearer than this a point counts as behind the camera.
constexpr float MIN_DEPTH = 0.01F;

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

SMouseTurn GetMouseTurn(const SCameraSettings& settings, float flX, float flY, float flRadiansPerPixel)
{
    const float flStep = flRadiansPerPixel * settings.flMouseFactor;
    return {.flYaw = -flX * flStep, .flPitch = (settings.bInvertMouseY ? flY : -flY) * flStep};
}

void SFlyCamera::Apply(const SCameraSettings& settings)
{
    flMoveSpeed = settings.flFlySpeed;
    flVerticalFov = settings.flFieldOfView * RADIANS_PER_DEGREE;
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

SFlyCamera EnterSphere(SFlyCamera camera, const SBounds& sphere, const IGround* pGround, float flEyeHeight)
{
    camera.position = sphere.center;
    camera.flPitch = 0.0F;
    if (pGround != nullptr)
    {
        if (const std::optional<float> ground = pGround->Find(sphere.center.flX, sphere.center.flY))
        {
            camera.position.flZ = std::max(camera.position.flZ, *ground + flEyeHeight);
        }
    }
    return camera;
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

SRay GetViewRay(const SFlyCamera& camera, float flX, float flY, float flAspect)
{
    const SVector3 forward = camera.GetForward();
    const SVector3 right = Normalize(Cross(forward, {0.0F, 0.0F, 1.0F}));
    const SVector3 up = Cross(right, forward);
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);
    const SVector3 direction = forward + right * (flX * flHalfHeight * flAspect) + up * (flY * flHalfHeight);
    return {camera.position, Normalize(direction)};
}

SViewCircle ProjectSphere(const SFlyCamera& camera, const SVector3& center, float flRadius, float flAspect)
{
    const SVector3 forward = camera.GetForward();
    const SVector3 right = Normalize(Cross(forward, {0.0F, 0.0F, 1.0F}));
    const SVector3 up = Cross(right, forward);
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);
    const SVector3 offset = center - camera.position;
    const float flDepth = Dot(offset, forward);
    SViewCircle circle;
    circle.flDistance = Length(offset);
    if (flDepth < MIN_DEPTH)
    {
        circle.flX = Dot(offset, right);
        circle.flY = Dot(offset, up);
        return circle;
    }
    circle.bInFront = true;
    circle.flX = Dot(offset, right) / (flDepth * flHalfHeight * flAspect);
    circle.flY = Dot(offset, up) / (flDepth * flHalfHeight);
    circle.flRadius = flRadius / (flDepth * flHalfHeight);
    return circle;
}

std::optional<SViewLine> ProjectLine(const SFlyCamera& camera, const SVector3& from, const SVector3& to, float flAspect)
{
    const SVector3 forward = camera.GetForward();
    const float flFrom = Dot(from - camera.position, forward);
    const float flTo = Dot(to - camera.position, forward);
    if (flFrom < MIN_DEPTH && flTo < MIN_DEPTH)
    {
        return std::nullopt;
    }
    SVector3 start = from;
    SVector3 end = to;
    // Cuts the line where it passes the plane at MIN_DEPTH.
    if (flFrom < MIN_DEPTH)
    {
        start = from + (to - from) * ((MIN_DEPTH - flFrom) / (flTo - flFrom));
    }
    else if (flTo < MIN_DEPTH)
    {
        end = to + (from - to) * ((MIN_DEPTH - flTo) / (flFrom - flTo));
    }
    const SViewCircle first = ProjectSphere(camera, start, 0.0F, flAspect);
    const SViewCircle second = ProjectSphere(camera, end, 0.0F, flAspect);
    return SViewLine{first.flX, first.flY, second.flX, second.flY};
}

SFlyCamera FrameSphere(SFlyCamera camera, const SBounds& sphere)
{
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);
    const float flDistance = std::max(sphere.flRadius / (flHalfHeight * FRAME_PART), MIN_FRAME_DISTANCE);
    camera.position = sphere.center - camera.GetForward() * flDistance;
    return camera;
}

SFlyCamera FaceSphere(SFlyCamera camera, const SBounds& sphere)
{
    const SVector3 offset = sphere.center - camera.position;
    const float flHorizontal = std::hypot(offset.flX, offset.flY);
    // Standing in its middle the camera keeps looking where it looks.
    if (flHorizontal > 0.0F || offset.flZ != 0.0F)
    {
        // The inverse of SFlyCamera::GetForward.
        camera.flYaw = std::atan2(-offset.flX, offset.flY);
        camera.flPitch =
            std::clamp(std::atan2(offset.flZ, flHorizontal), -SFlyCamera::MAX_PITCH, SFlyCamera::MAX_PITCH);
    }
    return FrameSphere(camera, sphere);
}

} // namespace amber
