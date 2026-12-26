/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    camera_test.cpp
 * Purpose: Tests of the cameras of the views.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/camera.hpp"
#include "world/ground.hpp"

#include <doctest/doctest.h>

#include <optional>

using amber::COrbitCamera;

TEST_CASE("the orbit camera stops short of straight up and keeps its distance in bounds")
{
    COrbitCamera camera;
    camera.Turn(0.0F, 10.0F);
    CHECK(camera.GetPitch() == doctest::Approx(COrbitCamera::MAX_PITCH));
    camera.Turn(0.0F, -20.0F);
    CHECK(camera.GetPitch() == doctest::Approx(-COrbitCamera::MAX_PITCH));

    camera.Zoom(100.0F);
    CHECK(camera.GetDistance() == doctest::Approx(COrbitCamera::MAX_DISTANCE));
    camera.Zoom(0.001F);
    CHECK(camera.GetDistance() == doctest::Approx(COrbitCamera::MIN_DISTANCE));
}

TEST_CASE("the orbit camera looks at the middle of the model from its distance")
{
    COrbitCamera camera;
    // Level, from the front: the camera lies on -Y of the middle.
    camera.Turn(-camera.GetYaw(), -camera.GetPitch());
    camera.Zoom(2.0F / camera.GetDistance());
    const amber::SBounds bounds = {{10.0F, 20.0F, 30.0F}, 5.0F};

    const amber::SOrbitView view = camera.GetView(bounds, 1.5F);
    CHECK(view.eye.flX == doctest::Approx(10.0F));
    CHECK(view.eye.flY == doctest::Approx(10.0F));
    CHECK(view.eye.flZ == doctest::Approx(30.0F));
    // The middle lands in the middle of the picture.
    const amber::SVector3 middle = amber::TransformPoint(view.viewProjection, bounds.center);
    CHECK(middle.flX == doctest::Approx(0.0F));
    CHECK(middle.flY == doctest::Approx(0.0F));
    // The light comes from the side of the camera and from above.
    CHECK(view.light.flY < 0.0F);
    CHECK(view.light.flZ > 0.0F);
}

TEST_CASE("the orbit camera blends the yaw between two steps")
{
    COrbitCamera camera;
    camera.Turn(-camera.GetYaw(), -camera.GetPitch());
    camera.BeginStep();
    camera.Turn(1.0F, 0.0F);
    const amber::SBounds bounds = {{0.0F, 0.0F, 0.0F}, 1.0F};

    const amber::SVector3 before = camera.GetView(bounds, 1.0F, 0.0F).eye;
    const amber::SVector3 after = camera.GetView(bounds, 1.0F, 1.0F).eye;
    CHECK(before.flX == doctest::Approx(0.0F));
    CHECK(after.flX > 0.0F);
    const amber::SVector3 halfway = camera.GetView(bounds, 1.0F, 0.5F).eye;
    CHECK(halfway.flX > 0.0F);
    CHECK(halfway.flX < after.flX);
}

TEST_CASE("the fly camera looks along Y at first angles and stops short of straight up")
{
    amber::SFlyCamera camera;
    camera.flPitch = 0.0F;
    const amber::SVector3 forward = camera.GetForward();
    CHECK(forward.flX == doctest::Approx(0.0F));
    CHECK(forward.flY == doctest::Approx(1.0F));
    CHECK(forward.flZ == doctest::Approx(0.0F));
    const amber::SVector3 right = camera.GetRight();
    CHECK(right.flX == doctest::Approx(1.0F));
    CHECK(right.flY == doctest::Approx(0.0F));

    // A quarter turn to the left looks along -X.
    camera.Turn(1.5707964F, 0.0F);
    CHECK(camera.GetForward().flX == doctest::Approx(-1.0F));

    camera.Turn(0.0F, 10.0F);
    CHECK(camera.flPitch == doctest::Approx(amber::SFlyCamera::MAX_PITCH));
    CHECK(camera.GetForward().flZ > 0.99F);
}

TEST_CASE("the fly camera flies along its view and faster when asked")
{
    amber::SFlyCamera camera;
    camera.flPitch = 0.0F;
    camera.Fly(1.0F, 0.0F, 0.0F, 1.0F, false);
    CHECK(camera.position.flY == doctest::Approx(amber::SFlyCamera::MOVE_SPEED));
    camera.Fly(0.0F, 1.0F, 1.0F, 0.5F, true);
    const float flFast = amber::SFlyCamera::MOVE_SPEED * amber::SFlyCamera::FAST_FACTOR * 0.5F;
    CHECK(camera.position.flX == doctest::Approx(flFast));
    CHECK(camera.position.flZ == doctest::Approx(flFast));
}

TEST_CASE("the mouse turns the view by the settings of the camera")
{
    amber::SCameraSettings settings;
    settings.flMouseFactor = 2.0F;
    // Right and down.
    amber::SMouseTurn turn = amber::GetMouseTurn(settings, 10.0F, 5.0F, 0.01F);
    CHECK(turn.flYaw == doctest::Approx(-0.2F));
    CHECK(turn.flPitch == doctest::Approx(-0.1F));
    settings.bInvertMouseY = true;
    turn = amber::GetMouseTurn(settings, 10.0F, 5.0F, 0.01F);
    CHECK(turn.flYaw == doctest::Approx(-0.2F));
    CHECK(turn.flPitch == doctest::Approx(0.1F));
}

TEST_CASE("the fly camera takes over speed and field of view")
{
    amber::SCameraSettings settings;
    settings.flFlySpeed = 40.0F;
    settings.flFieldOfView = 90.0F;
    amber::SFlyCamera camera;
    camera.Apply(settings);
    CHECK(camera.flMoveSpeed == doctest::Approx(40.0F));
    CHECK(camera.flVerticalFov == doctest::Approx(1.5708F));
}

TEST_CASE("the camera enters a sphere above the ground")
{
    class CFlatGround : public amber::IGround
    {
    public:
        std::optional<float> Find(float flX, float) const override
        {
            return flX < 100.0F ? std::optional(6.0F) : std::nullopt;
        }
    };
    const CFlatGround ground;
    amber::SFlyCamera camera;
    camera.flYaw = 1.0F;
    camera.flPitch = -0.5F;
    // The middle lies below the ground.
    const amber::SFlyCamera raised = amber::EnterSphere(camera, {{10.0F, 20.0F, 5.0F}, 50.0F}, &ground, 1.5F);
    CHECK(raised.position.flX == 10.0F);
    CHECK(raised.position.flY == 20.0F);
    CHECK(raised.position.flZ == doctest::Approx(7.5F));
    CHECK(raised.flYaw == 1.0F);
    CHECK(raised.flPitch == 0.0F);

    CHECK(amber::EnterSphere(camera, {{10.0F, 20.0F, 30.0F}, 50.0F}, &ground, 1.5F).position.flZ == 30.0F);
    CHECK(amber::EnterSphere(camera, {{200.0F, 20.0F, 5.0F}, 50.0F}, &ground, 1.5F).position.flZ == 5.0F);
    CHECK(amber::EnterSphere(camera, {{10.0F, 20.0F, 5.0F}, 50.0F}, nullptr, 1.5F).position.flZ == 5.0F);
}
