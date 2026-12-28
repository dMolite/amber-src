/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_volume_test.cpp
 * Purpose: Tests of the space of a location trigger: spheres, and boxes that
 *          are scaled, turned and off their center.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/trigger_volume.hpp"
#include "world/world.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

using amber::toolkit::ETriggerVolume;

TEST_CASE("a sphere trigger has the scale as its radius and ignores the model")
{
    // The model box is much larger and must not count.
    const amber::STriggerVolume sphere{
        ETriggerVolume::SPHERE, {10.0F, 20.0F, 5.0F}, {}, 4.0F, {{-9.0F, -9.0F, -9.0F}, {9.0F, 9.0F, 9.0F}}};
    CHECK(amber::GetEdgeShare(sphere, {10.0F, 20.0F, 5.0F}) == doctest::Approx(0.0F));
    CHECK(amber::GetEdgeShare(sphere, {10.0F, 23.0F, 5.0F}) == doctest::Approx(0.75F));
    CHECK(amber::Contains(sphere, {13.9F, 20.0F, 5.0F}));
    CHECK_FALSE(amber::Contains(sphere, {14.1F, 20.0F, 5.0F}));
    // A corner of the box around the sphere is outside.
    CHECK_FALSE(amber::Contains(sphere, {13.0F, 23.0F, 5.0F}));
}

TEST_CASE("a box trigger is turned and scaled with its placement")
{
    // 40 long, 2 deep and 8 high, a quarter turn around Z: the long side lies
    // along Y.
    const amber::STriggerVolume box{ETriggerVolume::BOX,
                                    {100.0F, 0.0F, 0.0F},
                                    {0.0F, 0.0F, std::numbers::pi_v<float> * 0.5F},
                                    2.0F,
                                    {{-10.0F, -0.5F, -2.0F}, {10.0F, 0.5F, 2.0F}}};
    CHECK(amber::Contains(box, {100.0F, 19.0F, 0.0F}));
    CHECK(amber::Contains(box, {100.0F, -19.0F, 3.9F}));
    CHECK_FALSE(amber::Contains(box, {100.0F, 21.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {102.0F, 0.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {100.0F, 0.0F, 4.1F}));
    // The nearest side decides.
    CHECK(amber::GetEdgeShare(box, {100.5F, 5.0F, 1.0F}) == doctest::Approx(0.5F));
}

TEST_CASE("the direction of the turn of a box trigger is the one of its placement")
{
    // An eighth turn: the long side points from the center to +X +Y.
    const amber::STriggerVolume box{ETriggerVolume::BOX,
                                    {},
                                    {0.0F, 0.0F, std::numbers::pi_v<float> * 0.25F},
                                    1.0F,
                                    {{-10.0F, -0.5F, -1.0F}, {10.0F, 0.5F, 1.0F}}};
    CHECK(amber::Contains(box, {5.0F, 5.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {5.0F, -5.0F, 0.0F}));
}

TEST_CASE("the model of a box trigger may lie beside its position")
{
    const amber::STriggerVolume box{ETriggerVolume::BOX, {}, {}, 1.0F, {{2.0F, -1.0F, -1.0F}, {6.0F, 1.0F, 1.0F}}};
    CHECK(amber::GetEdgeShare(box, {4.0F, 0.0F, 0.0F}) == doctest::Approx(0.0F));
    CHECK(amber::Contains(box, {5.9F, 0.0F, 0.0F}));
    CHECK_FALSE(amber::Contains(box, {0.0F, 0.0F, 0.0F}));
}

TEST_CASE("a trigger volume without a size contains nothing")
{
    CHECK_FALSE(amber::Contains({}, {}));
    // A flat box.
    CHECK_FALSE(amber::Contains({ETriggerVolume::BOX, {}, {}, 1.0F, {{-1.0F, -1.0F, 0.0F}, {1.0F, 1.0F, 0.0F}}}, {}));
}

TEST_CASE("the distance to the edge of a trigger volume is in meters")
{
    const amber::STriggerVolume sphere{ETriggerVolume::SPHERE, {10.0F, 0.0F, 0.0F}, {}, 4.0F, {}};
    CHECK(amber::GetEdgeDistance(sphere, {13.0F, 0.0F, 0.0F}) == doctest::Approx(-1.0F));
    CHECK(amber::GetEdgeDistance(sphere, {16.0F, 0.0F, 0.0F}) == doctest::Approx(2.0F));

    // 8 long and 4 wide and high.
    const amber::STriggerVolume box{ETriggerVolume::BOX, {}, {}, 2.0F, {{-2.0F, -1.0F, -1.0F}, {2.0F, 1.0F, 1.0F}}};
    CHECK(amber::GetEdgeDistance(box, {3.5F, 0.0F, 0.0F}) == doctest::Approx(-0.5F));
    CHECK(amber::GetEdgeDistance(box, {6.0F, 0.0F, 0.0F}) == doctest::Approx(2.0F));
    // Beside an edge of the box: 3 and 4 away from its sides.
    CHECK(amber::GetEdgeDistance(box, {7.0F, 6.0F, 0.0F}) == doctest::Approx(5.0F));
}

TEST_CASE("a level shows its sphere triggers as spheres and finds those around a point")
{
    // A flat model, so that nothing but the new model can be a sphere.
    amber::SLevel level;
    amber::SLevelModel& model = level.vecModels.emplace_back();
    model.strName = "Trigger";
    model.mesh.vecVertices = {{{-1.0F, -1.0F, -1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F}},
                              {{1.0F, -1.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F}},
                              {{1.0F, 1.0F, -1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F}}};
    model.mesh.vecParts = {{0, 0, 3}};
    const auto Add = [&level](const amber::SVector3& position, float flScale, std::optional<ETriggerVolume> volume)
    {
        level.vecPlacements.push_back({.uModel = 0,
                                       .position = position,
                                       .rotation = {},
                                       .flScale = flScale,
                                       .bHidden = true,
                                       .uPlacement = level.vecPlacements.size(),
                                       .bTrigger = true,
                                       .volume = volume});
    };
    Add({0.0F, 0.0F, 0.0F}, 5.0F, std::nullopt);
    Add({0.0F, 0.0F, 0.0F}, 5.0F, ETriggerVolume::SPHERE);
    Add({3.0F, 0.0F, 0.0F}, 2.0F, ETriggerVolume::BOX);

    const amber::CWorld world(std::move(level), std::nullopt, {});
    REQUIRE(world.GetLevel().vecModels.size() == 2);
    CHECK(world.GetLevel().vecPlacements[0].uModel == 0);
    CHECK(world.GetLevel().vecPlacements[1].uModel == 1);
    CHECK(world.GetLevel().vecPlacements[2].uModel == 0);
    // Placed, the model has the radius of the trigger on all sides.
    CHECK(world.GetPlacementSphere(1).flRadius == doctest::Approx(5.0F));
    for (const amber::SMeshVertex& vertex : world.GetLevel().vecModels[1].mesh.vecVertices)
    {
        CHECK(amber::Length(vertex.position) == doctest::Approx(1.0F));
    }

    CHECK(world.FindVolume(0) == nullptr);
    REQUIRE(world.FindVolume(2) != nullptr);
    CHECK(world.FindVolume(2)->eShape == ETriggerVolume::BOX);
    using Found = std::vector<std::size_t>;
    CHECK(world.FindVolumesAround({.position = {4.0F, 0.0F, 0.0F}}) == Found{1, 2});
    CHECK(world.FindVolumesAround({.position = {4.5F, 1.5F, 1.5F}}) == Found{1, 2});
    CHECK(world.FindVolumesAround({.position = {-4.5F, 0.0F, 0.0F}}) == Found{1});
    CHECK(world.FindVolumesAround({.position = {4.8F, 1.9F, 1.9F}}) == Found{2});
}
