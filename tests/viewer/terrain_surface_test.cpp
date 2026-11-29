/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_surface_test.cpp
 * Purpose: Tests of the approximate terrain surface with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/terrain_surface.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <string>
#include <vector>

namespace
{

// A grid of 16 steps over 16 units: divided along the lower left corner down to
// the depth of one square of 2 steps, which carries the given values.
amber::formats::STerrain MakeTerrain(const amber::formats::STerrainValue& lowerEdge)
{
    amber::formats::STerrain terrain;
    terrain.uGridSize = 16;
    terrain.flWidth = 16.0F;
    terrain.flHeightStep = 0.5F;
    for (std::uint32_t uSize = 16; uSize >= 2; uSize /= 2)
    {
        amber::formats::STerrainNode node{{0, 0, uSize}, 4, 0, {}};
        if (uSize == 2)
        {
            node.values[0] = lowerEdge;
        }
        terrain.vecNodes.push_back(node);
        const std::uint32_t uHalf = uSize / 2;
        terrain.vecLeaves.push_back({uHalf, 0, uHalf});
        terrain.vecLeaves.push_back({uHalf, uHalf, uHalf});
        terrain.vecLeaves.push_back({0, uHalf, uHalf});
    }
    terrain.vecLeaves.push_back({0, 0, 1});
    return terrain;
}

// Marks on every point with even coordinates, on the plane z = 10 + x / 2 + y / 4.
std::vector<amber::SVector3> MakeMarks()
{
    std::vector<amber::SVector3> vecMarks;
    for (int iY = 0; iY < 16; iY += 2)
    {
        for (int iX = 0; iX < 16; iX += 2)
        {
            const auto flX = static_cast<float>(iX);
            const auto flY = static_cast<float>(iY);
            vecMarks.push_back({flX, flY, 10.0F + flX / 2.0F + flY / 4.0F});
        }
    }
    return vecMarks;
}

// The height of the surface at one of its vertices.
float HeightAt(const amber::STerrainSurface& surface, float flX, float flY)
{
    for (const amber::SMeshVertex& vertex : surface.mesh.vecVertices)
    {
        if (vertex.position.flX == flX && vertex.position.flY == flY)
        {
            return vertex.position.flZ;
        }
    }
    FAIL("no vertex at the point");
    return 0.0F;
}

} // namespace

TEST_CASE("terrain surface follows the marks")
{
    std::string strError;
    const auto surface = amber::BuildTerrainSurface(MakeTerrain({0, false}), MakeMarks(), strError);
    INFO(strError);
    REQUIRE(surface.has_value());
    CHECK(surface->uMarks == 64);
    CHECK(surface->flError < 0.05F);
    CHECK(surface->mesh.vecVertices.size() % 3 == 0);
    REQUIRE(surface->mesh.vecParts.size() == 1);
    CHECK(surface->mesh.vecParts[0].uVertexCount == surface->mesh.vecVertices.size());
    CHECK(HeightAt(*surface, 4.0F, 2.0F) == doctest::Approx(12.5F).epsilon(0.02));
}

TEST_CASE("terrain surface adds the values of the file to the new points")
{
    std::string strError;
    const auto flat = amber::BuildTerrainSurface(MakeTerrain({0, false}), MakeMarks(), strError);
    const auto plain = amber::BuildTerrainSurface(MakeTerrain({6, false}), MakeMarks(), strError);
    const auto high = amber::BuildTerrainSurface(MakeTerrain({14, true}), MakeMarks(), strError);
    REQUIRE(flat.has_value());
    REQUIRE(plain.has_value());
    REQUIRE(high.has_value());

    // The middle of the lower edge of the square of 2 steps is the point (1, 0).
    const float flBase = HeightAt(*flat, 1.0F, 0.0F);
    // Value times 0.75 times the height step.
    CHECK(HeightAt(*plain, 1.0F, 0.0F) - flBase == doctest::Approx(6.0F * 0.75F * 0.5F).epsilon(0.001));
    // The highest bit of the width 4 counts half: 14 stands for 14 - 8 / 2.
    CHECK(HeightAt(*high, 1.0F, 0.0F) - flBase == doctest::Approx(-10.0F * 0.75F * 0.5F).epsilon(0.001));
}

TEST_CASE("the height correction pulls the surface to the marks")
{
    std::vector<amber::SVector3> vecMarks = MakeMarks();
    // One mark which the coarse levels cannot follow.
    vecMarks[27].flZ += 3.0F;
    std::string strError;
    const auto surface = amber::BuildTerrainSurface(MakeTerrain({0, false}), vecMarks, strError);
    REQUIRE(surface.has_value());
    const amber::CMeshHeights plain(surface->mesh);
    const amber::CMeshHeights corrected(surface->correctedMesh);
    const amber::SVector3& mark = vecMarks[27];
    const auto before = plain.Find(mark.flX, mark.flY);
    const auto after = corrected.Find(mark.flX, mark.flY);
    REQUIRE(before.has_value());
    REQUIRE(after.has_value());
    CHECK(std::abs(*after - mark.flZ) < std::abs(*before - mark.flZ));
    // Away from that mark the others hold the surface where it is.
    const auto away = corrected.Find(13.0F, 13.0F);
    REQUIRE(away.has_value());
    CHECK(*away == doctest::Approx(*plain.Find(13.0F, 13.0F)).epsilon(0.02));
    CHECK(surface->vecCorrectedLines.size() == surface->vecLines.size());
    CHECK_FALSE(plain.Find(-100.0F, 0.0F).has_value());
}

TEST_CASE("flat meshes are laid onto the ground")
{
    // The ground rises with x.
    amber::SMesh ground;
    ground.vecVertices = {{{0.0F, 0.0F, 0.0F}, {}, {}}, {{20.0F, 0.0F, 10.0F}, {}, {}}, {{0.0F, 20.0F, 0.0F}, {}, {}}};
    amber::SMesh flat;
    flat.vecVertices = {{{0.0F, 0.0F, 0.0F}, {}, {0.0F, 0.0F}},
                        {{8.0F, 0.0F, 0.0F}, {}, {1.0F, 0.0F}},
                        {{0.0F, 8.0F, 0.0F}, {}, {0.0F, 1.0F}}};
    flat.vecParts = {{2, 0, 3}};
    const amber::SMatrix4 identity = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    const std::vector<amber::SDrapedInstance> vecInstances = {{identity, 0.5F}};

    const amber::SMesh result = amber::DrapeMesh(flat, vecInstances, amber::CMeshHeights(ground));

    REQUIRE(result.vecParts.size() == 1);
    CHECK(result.vecParts[0].uMaterialSlot == 2);
    CHECK(result.vecParts[0].uVertexCount == result.vecVertices.size());
    // Cut into 4 parts per edge, as the longest edge is about 11.3 units.
    CHECK(result.vecVertices.size() == 16 * 3);
    for (const amber::SMeshVertex& vertex : result.vecVertices)
    {
        CHECK(vertex.position.flZ == doctest::Approx(vertex.position.flX / 2.0F + 0.5F));
        CHECK(vertex.textureCoordinate.flX == doctest::Approx(vertex.position.flX / 8.0F));
    }
}

TEST_CASE("terrain surface needs enough marks inside the area")
{
    std::string strError;
    const std::vector<amber::SVector3> vecOutside(100, {-5.0F, 3.0F, 1.0F});
    CHECK_FALSE(amber::BuildTerrainSurface(MakeTerrain({0, false}), vecOutside, strError).has_value());
    CHECK(strError == "0 height marks lie inside the area, at least 30 are needed");
}

TEST_CASE("ground marks have to agree with their neighbours")
{
    const std::vector<amber::SVector3> vecPositions = {{0.0F, 0.0F, 5.0F},
                                                       {1.0F, 0.0F, 5.5F},
                                                       {0.0F, 1.0F, 5.2F},
                                                       // High above the others.
                                                       {1.0F, 1.0F, 30.0F},
                                                       // Alone.
                                                       {100.0F, 100.0F, 5.0F}};
    CHECK(amber::SelectGroundMarks(vecPositions).size() == 3);
}

TEST_CASE("the foot point of a mesh has its lowest height")
{
    amber::SMesh mesh;
    mesh.vecVertices = {{{0.0F, 0.0F, -1.5F}, {}, {}}, {{1.0F, 0.0F, 2.0F}, {}, {}}, {{0.0F, 1.0F, 0.0F}, {}, {}}};
    // Twice as large and 10 units up.
    const amber::SMatrix4 transform = {{2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 5, 6, 10, 1}};

    const amber::SVector3 foot = amber::FindFootPoint(mesh, {5.0F, 6.0F, 10.0F}, transform);

    CHECK(foot.flX == 5.0F);
    CHECK(foot.flY == 6.0F);
    CHECK(foot.flZ == doctest::Approx(7.0F));
}

TEST_CASE("rocks and foundation walls are further marks")
{
    // Two points of a bottom and one far above them.
    amber::SMesh mesh;
    mesh.vecVertices = {{{0.0F, 0.0F, 0.0F}, {}, {}}, {{4.0F, 2.0F, 0.1F}, {}, {}}, {{9.0F, 9.0F, 3.0F}, {}, {}}};
    // 10 units up.
    const amber::SMatrix4 transform = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 10, 1}};

    std::vector<amber::SVector3> vecMarks;
    amber::AppendObjectMarks("TBoulderC01-00", mesh, transform, vecMarks);
    REQUIRE(vecMarks.size() == 1);
    CHECK(vecMarks[0].flX == 2.0F);
    CHECK(vecMarks[0].flY == 1.0F);
    CHECK(vecMarks[0].flZ == doctest::Approx(10.0F));

    // A wall gives each point of its bottom, those close to each other once.
    mesh.vecVertices.push_back({{4.2F, 2.0F, 0.0F}, {}, {}});
    amber::AppendObjectMarks("SFoundWall01-00", mesh, transform, vecMarks);
    REQUIRE(vecMarks.size() == 3);
    CHECK(vecMarks[2].flX == 4.0F);
    CHECK(vecMarks[2].flY == 2.0F);
    CHECK(vecMarks[2].flZ == doctest::Approx(10.0F));

    amber::AppendObjectMarks("PCrate-00", mesh, transform, vecMarks);
    amber::AppendObjectMarks("TBoulderC02-00", amber::SMesh{}, transform, vecMarks);
    CHECK(vecMarks.size() == 3);
}

TEST_CASE("plants are marks of the ground")
{
    CHECK(amber::IsGroundPlant("VFern01-00"));
    CHECK(amber::IsGroundPlant("VpnTree02-00"));
    CHECK(amber::IsGroundPlant("vscotpine-00"));
    CHECK_FALSE(amber::IsGroundPlant("TrnObj_Patch-00"));
    CHECK_FALSE(amber::IsGroundPlant(""));
}
