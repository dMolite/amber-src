/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    matrix_test.cpp
 * Purpose: Tests of the camera matrices.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "math/matrix.hpp"

#include <doctest/doctest.h>

using amber::SVector3;

namespace
{

void CheckVector(const SVector3& actual, float flX, float flY, float flZ)
{
    CHECK(actual.flX == doctest::Approx(flX).epsilon(0.001));
    CHECK(actual.flY == doctest::Approx(flY).epsilon(0.001));
    CHECK(actual.flZ == doctest::Approx(flZ).epsilon(0.001));
}

} // namespace

TEST_CASE("look-at puts the target straight ahead with z as up")
{
    const amber::SMatrix4 view = amber::LookAt({0.0F, -5.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F});
    CheckVector(amber::TransformPoint(view, {0.0F, 0.0F, 0.0F}), 0.0F, 0.0F, -5.0F);
    CheckVector(amber::TransformPoint(view, {1.0F, 0.0F, 0.0F}), 1.0F, 0.0F, -5.0F);
    CheckVector(amber::TransformPoint(view, {0.0F, 0.0F, 2.0F}), 0.0F, 2.0F, -5.0F);
}

TEST_CASE("perspective maps the near and far plane to the depth limits")
{
    const amber::SMatrix4 projection = amber::Perspective(1.5707963F, 2.0F, 1.0F, 10.0F);
    CHECK(amber::TransformPoint(projection, {0.0F, 0.0F, -1.0F}).flZ == doctest::Approx(-1.0F));
    CHECK(amber::TransformPoint(projection, {0.0F, 0.0F, -10.0F}).flZ == doctest::Approx(1.0F));
    // 90 degrees vertically and twice as wide: this point is the upper right corner.
    CheckVector(amber::TransformPoint(projection, {2.0F, 1.0F, -1.0F}), 1.0F, 1.0F, -1.0F);
}

TEST_CASE("a direction is turned and scaled but not shifted")
{
    amber::SMatrix4 transform;
    // A quarter turn around Z, twice the size, moved by 3 in X.
    transform.flValues = {0, 2, 0, 0, -2, 0, 0, 0, 0, 0, 2, 0, 3, 0, 0, 1};
    CheckVector(amber::TransformDirection(transform, {1.0F, 0.0F, 0.0F}), 0.0F, 2.0F, 0.0F);
    CheckVector(amber::TransformDirection(transform, {0.0F, 0.0F, 1.0F}), 0.0F, 0.0F, 2.0F);
    CheckVector(amber::TransformPoint(transform, {1.0F, 0.0F, 0.0F}), 3.0F, 2.0F, 0.0F);
}

TEST_CASE("multiply applies the right matrix first")
{
    amber::SMatrix4 move;
    move.flValues = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 3, 0, 0, 1};
    amber::SMatrix4 scale;
    scale.flValues = {2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 1};

    CheckVector(amber::TransformPoint(amber::Multiply(move, scale), {1.0F, 0.0F, 0.0F}), 5.0F, 0.0F, 0.0F);
    CheckVector(amber::TransformPoint(amber::Multiply(scale, move), {1.0F, 0.0F, 0.0F}), 8.0F, 0.0F, 0.0F);
}
