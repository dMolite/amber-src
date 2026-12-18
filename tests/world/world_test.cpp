/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_test.cpp
 * Purpose: Tests of the world without OpenGL: what a ray meets of what is
 *          shown, the spheres and views of placements, laying the flat
 *          objects onto the surface, finding them there and where the camera
 *          starts.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/world.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{

// A square of 2 by 2 around the origin, flat at height 0.
amber::SMesh MakeSquare(float flHalf)
{
    amber::SMesh mesh;
    const auto Vertex = [](float flX, float flY)
    { return amber::SMeshVertex{{flX, flY, 0.0F}, {0.0F, 0.0F, 1.0F}, {}}; };
    mesh.vecVertices = {Vertex(-flHalf, -flHalf), Vertex(flHalf, -flHalf), Vertex(flHalf, flHalf),
                        Vertex(-flHalf, -flHalf), Vertex(flHalf, flHalf),  Vertex(-flHalf, flHalf)};
    mesh.vecParts = {{0, 0, 6}};
    return mesh;
}

// One square model, placed as a visible object at x 0 (region placement 10),
// a hidden one at x 5 (11) and a trigger at x 10 (12).
amber::SLevel MakeLevel()
{
    amber::SLevel level;
    amber::SLevelModel model;
    model.strName = "TrnObjSquare";
    model.mesh = MakeSquare(1.0F);
    model.bHasMapping = false;
    level.vecModels.push_back(model);
    level.vecPlacements = {
        {0, {0.0F, 0.0F, 0.0F}, {}, 1.0F, false, 10, false},
        {0, {5.0F, 0.0F, 0.0F}, {}, 1.0F, true, 11, false},
        {0, {10.0F, 0.0F, 0.0F}, {}, 2.0F, true, 12, true},
    };
    return level;
}

// Straight down onto the point x, y.
amber::SRay Down(float flX, float flY)
{
    return {{flX, flY, 50.0F}, {0.0F, 0.0F, -1.0F}};
}

} // namespace

TEST_CASE("a ray finds only the placements that are shown")
{
    const amber::CWorld world(MakeLevel(), std::nullopt, {});
    const amber::SShownParts plain;

    CHECK(world.Inspect(Down(0.5F, 0.5F), plain).seen == std::optional<std::size_t>(0));
    CHECK_FALSE(world.Inspect(Down(5.5F, 0.5F), plain).seen.has_value());
    CHECK_FALSE(world.Inspect(Down(10.5F, 0.5F), plain).seen.has_value());

    amber::SShownParts all;
    all.bHidden = true;
    all.bTriggers = true;
    CHECK(world.Inspect(Down(5.5F, 0.5F), all).seen == std::optional<std::size_t>(1));
    CHECK(world.Inspect(Down(10.5F, 0.5F), all).seen == std::optional<std::size_t>(2));
    CHECK_FALSE(world.Inspect(Down(3.0F, 0.5F), all).seen.has_value());

    // Triggers have a setting of their own.
    amber::SShownParts hidden;
    hidden.bHidden = true;
    CHECK(world.IsShown(1, hidden));
    CHECK_FALSE(world.IsShown(2, hidden));
}

TEST_CASE("placements of the region are found with their spheres")
{
    const amber::CWorld world(MakeLevel(), std::nullopt, {});

    CHECK(world.FindPlacement(12) == std::optional<std::size_t>(2));
    CHECK_FALSE(world.FindPlacement(13).has_value());

    // The square reaches 1 from its middle; the trigger is twice as large.
    const amber::SBounds sphere = world.GetPlacementSphere(2);
    CHECK(sphere.center.flX == doctest::Approx(10.0F));
    CHECK(sphere.flRadius == doctest::Approx(2.0F * world.GetPlacementSphere(0).flRadius));

    const std::string strText = world.DescribePlacement(0);
    CHECK(strText.find("TrnObjSquare (placement 0)") != std::string::npos);
    CHECK(strText.find("at 0.0 0.0 0.0") != std::string::npos);
}

TEST_CASE("the flat objects on the surface are found where the ray meets it")
{
    const amber::CWorld world(MakeLevel(), MakeSquare(20.0F), {true, false, false});
    REQUIRE(world.HasSurface());
    REQUIRE(world.GetGround() != nullptr);
    CHECK(world.GetGround()->Find(3.0F, 4.0F) == std::optional<float>(0.0F));

    amber::SShownParts shown;
    shown.bTerrain = true;
    const amber::SWorldHit hit = world.Inspect(Down(0.5F, 0.5F), shown);
    REQUIRE(hit.ground.has_value());
    CHECK(hit.ground->flX == doctest::Approx(0.5F));
    CHECK(hit.ground->flZ == doctest::Approx(0.0F));
    // The laid object is found on the surface, not as an object of its own.
    CHECK(hit.laid == std::optional<std::size_t>(0));
    CHECK_FALSE(hit.seen.has_value());

    CHECK(world.FindLaid({3.0F, 3.0F, 0.0F}).empty());
    CHECK(world.DescribeGround({0.5F, 0.5F, 0.0F}).find("lying there: TrnObjSquare") != std::string::npos);
}

TEST_CASE("terrain objects are laid onto the surface whatever their own height and slope")
{
    // As the large grounds of the level lab: far below the surface and not
    // flat, here rising by 1 for every 2 along x.
    amber::SLevel level;
    amber::SLevelModel ground;
    ground.strName = "TrnObj_Ground";
    ground.mesh = MakeSquare(2.0F);
    for (amber::SMeshVertex& vertex : ground.mesh.vecVertices)
    {
        vertex.position.flZ = vertex.position.flX * 0.5F;
    }
    ground.bHasMapping = true;
    amber::SLevelModel rock = ground;
    rock.strName = "Rock";
    level.vecModels = {ground, rock};
    level.vecPlacements = {
        {0, {0.0F, 0.0F, -30.0F}, {}, 1.0F, false, 10, false},
        {1, {5.0F, 0.0F, -30.0F}, {}, 1.0F, false, 11, false},
        {0, {-5.0F, 0.0F, -30.0F}, {}, 1.0F, true, 12, false},
    };

    std::vector<bool> vecDraped;
    const std::optional<amber::SLevelModel> draped = amber::BuildDrapedModel(level, MakeSquare(20.0F), vecDraped);
    // Only the visible terrain object, not the other model or the hidden copy.
    CHECK(vecDraped == std::vector<bool>{true, false, false});
    REQUIRE(draped.has_value());
    REQUIRE_FALSE(draped->mesh.vecVertices.empty());
    // It lies just above the flat surface and covers its whole square of 4 by 4.
    float flArea = 0.0F;
    for (std::size_t i = 0; i + 2 < draped->mesh.vecVertices.size(); i += 3)
    {
        const amber::SVector3& a = draped->mesh.vecVertices[i].position;
        const amber::SVector3& b = draped->mesh.vecVertices[i + 1].position;
        const amber::SVector3& c = draped->mesh.vecVertices[i + 2].position;
        flArea += std::abs((b.flX - a.flX) * (c.flY - a.flY) - (b.flY - a.flY) * (c.flX - a.flX)) / 2.0F;
        for (const amber::SVector3& corner : {a, b, c})
        {
            CHECK(corner.flZ == doctest::Approx(amber::TERRAIN_OBJECT_LIFT));
        }
    }
    CHECK(flArea == doctest::Approx(16.0F));
}

TEST_CASE("the camera starts at the named object or above the middle")
{
    const amber::CWorld world(MakeLevel(), std::nullopt, {});

    // Hidden placements are not looked at, so this finds the first one.
    const amber::SFlyCamera named = world.GetStartCamera("square");
    const amber::SViewCircle circle = amber::ProjectSphere(named, {0.0F, 0.0F, 0.0F}, 1.0F, 1.0F);
    CHECK(circle.bInFront);
    CHECK(circle.flX == doctest::Approx(0.0F).epsilon(0.001));
    CHECK(circle.flY == doctest::Approx(0.0F).epsilon(0.001));

    const amber::SFlyCamera overview = world.GetStartCamera({});
    CHECK(amber::ProjectSphere(overview, {5.0F, 0.0F, 0.0F}, 1.0F, 1.0F).bInFront);
}

TEST_CASE("the camera starts above the terrain when the placements lie below it")
{
    amber::SLevel level = MakeLevel();
    for (amber::SLevelPlacement& placement : level.vecPlacements)
    {
        placement.position.flZ = -100.0F;
    }
    const amber::CWorld world(std::move(level), MakeSquare(200.0F), {true, false, false});
    REQUIRE(world.GetGround() != nullptr);

    const amber::SFlyCamera overview = world.GetStartCamera({});
    CHECK(overview.position.flZ >= 10.0F);
    // It still looks at the middle, now on the ground.
    CHECK(amber::ProjectSphere(overview, {5.0F, 0.0F, 0.0F}, 1.0F, 1.0F).bInFront);
}

TEST_CASE("the projections of a fly camera match its view ray")
{
    amber::SFlyCamera camera;
    camera.position = {1.0F, 2.0F, 3.0F};
    camera.flYaw = 0.3F;
    camera.flPitch = 0.1F;
    constexpr float ASPECT = 1.5F;

    // The middle of the view looks straight ahead.
    const amber::SRay middle = amber::GetViewRay(camera, 0.0F, 0.0F, ASPECT);
    const amber::SVector3 forward = camera.GetForward();
    CHECK(middle.direction.flX == doctest::Approx(forward.flX));
    CHECK(middle.direction.flY == doctest::Approx(forward.flY));
    CHECK(middle.direction.flZ == doctest::Approx(forward.flZ));

    // A point on a view ray lies at the same place of the view.
    const amber::SRay corner = amber::GetViewRay(camera, 0.5F, -0.25F, ASPECT);
    const amber::SViewCircle circle =
        amber::ProjectSphere(camera, corner.origin + corner.direction * 10.0F, 0.0F, ASPECT);
    CHECK(circle.bInFront);
    CHECK(circle.flX == doctest::Approx(0.5F));
    CHECK(circle.flY == doctest::Approx(-0.25F));

    // Behind the camera only the direction is known.
    CHECK_FALSE(amber::ProjectSphere(camera, camera.position - forward * 5.0F, 1.0F, ASPECT).bInFront);

    // A line that passes behind the camera is cut off there; one wholly behind
    // is not shown.
    CHECK(amber::ProjectLine(camera, camera.position + forward * 5.0F, camera.position - forward * 5.0F, ASPECT));
    CHECK_FALSE(amber::ProjectLine(camera, camera.position - forward * 5.0F, camera.position - forward * 6.0F, ASPECT));
}

TEST_CASE("a framed sphere fills half of the view")
{
    amber::SFlyCamera camera;
    const amber::SBounds sphere = {{20.0F, 30.0F, 5.0F}, 4.0F};

    const amber::SFlyCamera faced = amber::FaceSphere(camera, sphere);
    const amber::SViewCircle circle = amber::ProjectSphere(faced, sphere.center, sphere.flRadius, 1.0F);
    CHECK(circle.bInFront);
    CHECK(circle.flX == doctest::Approx(0.0F).epsilon(0.001));
    CHECK(circle.flY == doctest::Approx(0.0F).epsilon(0.001));
    CHECK(circle.flRadius == doctest::Approx(0.5F));

    // A tiny sphere keeps the camera at a small distance.
    const amber::SFlyCamera near = amber::FrameSphere(camera, {{0.0F, 0.0F, 0.0F}, 0.001F});
    CHECK(amber::Length(near.position) == doctest::Approx(2.0F));
}
