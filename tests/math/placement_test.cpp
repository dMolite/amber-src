/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    placement_test.cpp
 * Purpose: Tests of the placement matrices.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "math/placement.hpp"

#include <doctest/doctest.h>

#include <numbers>
#include <string_view>

namespace
{

constexpr float QUARTER_TURN = std::numbers::pi_v<float> / 2.0F;

const amber::SRotationConvention& Convention(std::string_view strName)
{
    for (const amber::SRotationConvention& convention : amber::ROTATION_CONVENTIONS)
    {
        if (strName == convention.szName)
        {
            return convention;
        }
    }
    FAIL("unknown convention");
    return amber::ROTATION_CONVENTIONS[0];
}

void CheckPoint(const amber::SMatrix4& matrix, const amber::SVector3& point, const amber::SVector3& expected)
{
    const amber::SVector3 result = amber::TransformPoint(matrix, point);
    CHECK(result.flX == doctest::Approx(expected.flX).epsilon(0.001));
    CHECK(result.flY == doctest::Approx(expected.flY).epsilon(0.001));
    CHECK(result.flZ == doctest::Approx(expected.flZ).epsilon(0.001));
}

} // namespace

TEST_CASE("a placement without rotation scales and moves")
{
    const amber::SMatrix4 matrix =
        amber::PlacementMatrix({10.0F, 20.0F, 30.0F}, {0.0F, 0.0F, 0.0F}, 2.0F, amber::ROTATION_CONVENTIONS[0]);
    CheckPoint(matrix, {1.0F, -1.0F, 0.5F}, {12.0F, 18.0F, 31.0F});
}

TEST_CASE("each axis turns by the right hand rule")
{
    const amber::SVector3 origin = {0.0F, 0.0F, 0.0F};
    const auto& convention = Convention("X Y Z");
    CheckPoint(amber::PlacementMatrix(origin, {QUARTER_TURN, 0.0F, 0.0F}, 1.0F, convention), {0.0F, 1.0F, 0.0F},
               {0.0F, 0.0F, 1.0F});
    CheckPoint(amber::PlacementMatrix(origin, {0.0F, QUARTER_TURN, 0.0F}, 1.0F, convention), {0.0F, 0.0F, 1.0F},
               {1.0F, 0.0F, 0.0F});
    CheckPoint(amber::PlacementMatrix(origin, {0.0F, 0.0F, QUARTER_TURN}, 1.0F, convention), {1.0F, 0.0F, 0.0F},
               {0.0F, 1.0F, 0.0F});
}

TEST_CASE("the convention of the game comes first")
{
    const amber::SRotationConvention& game = amber::ROTATION_CONVENTIONS[0];
    CHECK(game.iAxes == std::array<int, 3>{0, 1, 2});
    CHECK(game.flSign == 1.0F);
}

TEST_CASE("the convention decides the order and the direction")
{
    const amber::SVector3 origin = {0.0F, 0.0F, 0.0F};
    const amber::SVector3 angles = {QUARTER_TURN, 0.0F, QUARTER_TURN};
    const amber::SVector3 point = {0.0F, 1.0F, 0.0F};
    // X first: Y goes to Z, which the turn around Z leaves alone.
    CheckPoint(amber::PlacementMatrix(origin, angles, 1.0F, Convention("X Y Z")), point, {0.0F, 0.0F, 1.0F});
    // Z first: Y goes to -X, which the turn around X leaves alone.
    CheckPoint(amber::PlacementMatrix(origin, angles, 1.0F, Convention("Z Y X")), point, {-1.0F, 0.0F, 0.0F});
    CheckPoint(amber::PlacementMatrix(origin, angles, 1.0F, Convention("Z Y X inverted")), point, {1.0F, 0.0F, 0.0F});
}
