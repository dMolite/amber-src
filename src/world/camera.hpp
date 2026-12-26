/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    camera.hpp
 * Purpose: The cameras of the views: the orbit camera, which circles around
 *          a model and looks at its middle, the fly camera of the levels and
 *          the smooth flight of a fly camera to another place; where points
 *          and spheres lie in the view of a fly camera.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/config.hpp"
#include "math/matrix.hpp"
#include "math/vector.hpp"
#include "world/ground.hpp"
#include "world/mesh_data.hpp"
#include "world/picking.hpp"

#include <optional>

namespace amber
{

// What the camera sees of a model.
struct SOrbitView
{
    SMatrix4 viewProjection;
    SVector3 eye;
    // From the model towards the light, which shines from slightly above the
    // camera.
    SVector3 light;
};

// Z is taken as up, which makes the models stand upright. The distance is
// counted in radii of the model, so that every model fills the picture alike.
class COrbitCamera
{
public:
    static constexpr float MAX_PITCH = 1.5F; // just short of straight up
    static constexpr float MIN_DISTANCE = 1.2F;
    static constexpr float MAX_DISTANCE = 20.0F;

    // Radians; the pitch stops short of straight up and down.
    void Turn(float flYaw, float flPitch);

    // Multiplies the distance, within MIN_DISTANCE and MAX_DISTANCE.
    void Zoom(float flFactor);

    // Keeps the current yaw, so that GetView can blend from it to the next
    // one. Call at the start of each step of a fixed rate.
    void BeginStep()
    {
        m_flPreviousYaw = m_flYaw;
    }

    // flAlpha 0 shows the yaw of the last BeginStep, 1 the current one.
    // flAspect is width by height of the picture.
    SOrbitView GetView(const SBounds& bounds, float flAspect, float flAlpha = 1.0F) const;

    float GetYaw() const
    {
        return m_flYaw;
    }

    float GetPitch() const
    {
        return m_flPitch;
    }

    float GetDistance() const
    {
        return m_flDistance;
    }

private:
    // Starts at an angle, many models would otherwise be seen end-on.
    float m_flYaw = 1.1F;
    float m_flPreviousYaw = 1.1F;
    float m_flPitch = 0.35F;
    float m_flDistance = 3.0F;
};

// How far a movement of the mouse turns a view, in radians.
struct SMouseTurn
{
    // Positive to the left.
    float flYaw = 0.0F;
    // Positive when the view goes up.
    float flPitch = 0.0F;
};

// The turn for a movement by flX pixels to the right and flY down, where one
// pixel turns by flRadiansPerPixel at the usual speed.
SMouseTurn GetMouseTurn(const SCameraSettings& settings, float flX, float flY, float flRadiansPerPixel);

// A camera that flies freely through a level, given by its position and two
// angles. Z is up.
struct SFlyCamera
{
    static constexpr float MAX_PITCH = 1.5F;   // just short of straight up
    static constexpr float MOVE_SPEED = 15.0F; // units per second
    // Speed while the fast key is held, as a multiple of flMoveSpeed.
    static constexpr float FAST_FACTOR = 8.0F;
    static constexpr float VERTICAL_FOV = 1.0F; // radians

    SVector3 position = {0.0F, 0.0F, 0.0F};
    // Around Z; 0 looks along Y.
    float flYaw = 0.0F;
    // Up from the horizontal, within MAX_PITCH.
    float flPitch = -0.2F;
    // Units per second.
    float flMoveSpeed = MOVE_SPEED;
    // The vertical field of view, in radians.
    float flVerticalFov = VERTICAL_FOV;

    // Takes over the speed and the field of view.
    void Apply(const SCameraSettings& settings);

    // Radians; the pitch stops short of straight up and down.
    void Turn(float flYawStep, float flPitchStep);

    // Flies along the view, to the right and straight up, each from -1 to 1,
    // for flSeconds at flMoveSpeed, or FAST_FACTOR times that if bFast.
    void Fly(float flForward, float flRight, float flUp, float flSeconds, bool bFast);

    // Of length 1.
    SVector3 GetForward() const;

    // Horizontal and of length 1, to the right of the view.
    SVector3 GetRight() const;
};

// Where a sphere lies in a view.
struct SViewCircle
{
    // The middle, from -1 at the left to 1 at the right and from -1 at the
    // bottom to 1 at the top; behind the camera only the direction to it.
    float flX = 0.0F;
    float flY = 0.0F;
    // In the units of flY, so a half of the height of the view is 1.
    float flRadius = 0.0F;
    // From the camera to the middle.
    float flDistance = 0.0F;
    bool bInFront = false;
};

// A line as it lies in a view, cut off where it passes behind the camera. The
// points in the units of SViewCircle::flX and flY.
struct SViewLine
{
    float flX0 = 0.0F;
    float flY0 = 0.0F;
    float flX1 = 0.0F;
    float flY1 = 0.0F;
};

// The ray from camera through a point of the view, with flX from -1 at the left
// to 1 at the right and flY from -1 at the bottom to 1 at the top; flAspect is
// the width of the view by its height.
SRay GetViewRay(const SFlyCamera& camera, float flX, float flY, float flAspect);

// The opposite: where the sphere at center with flRadius lies in the view of
// camera with the aspect flAspect.
SViewCircle ProjectSphere(const SFlyCamera& camera, const SVector3& center, float flRadius, float flAspect);

// The line from from to to in the view of camera with the aspect flAspect;
// nothing if all of it lies behind the camera.
std::optional<SViewLine> ProjectLine(const SFlyCamera& camera, const SVector3& from, const SVector3& to,
                                     float flAspect);

// camera, moved along its view so that sphere fills about half of the height
// of the view.
SFlyCamera FrameSphere(SFlyCamera camera, const SBounds& sphere);

// The same after turning camera towards the sphere, as when flying there.
SFlyCamera FaceSphere(SFlyCamera camera, const SBounds& sphere);

// camera, put into the middle of sphere, but at least flEyeHeight above the
// ground; it looks straight ahead in the direction it had. pGround may be
// nullptr.
SFlyCamera EnterSphere(SFlyCamera camera, const SBounds& sphere, const IGround* pGround, float flEyeHeight);

// Moves a fly camera smoothly to another place and direction, so that the
// user keeps the bearings when the view jumps to an object.
class CCameraFlight
{
public:
    static constexpr float FLIGHT_SECONDS = 0.5F;

    // Starts a flight from from to to; a flight underway is replaced.
    void Start(const SFlyCamera& from, const SFlyCamera& to);

    // Ends the flight where it is, for example when the user moves.
    void Stop()
    {
        m_bFlying = false;
    }

    bool IsFlying() const
    {
        return m_bFlying;
    }

    // Flies on by flSeconds and sets camera to where the flight is. Does
    // nothing without a flight.
    void Update(float flSeconds, SFlyCamera& camera);

private:
    SFlyCamera m_from;
    SFlyCamera m_to;
    float m_flElapsed = 0.0F;
    bool m_bFlying = false;
};

} // namespace amber
