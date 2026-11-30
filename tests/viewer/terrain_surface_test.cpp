/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_surface_test.cpp
 * Purpose: Tests of the terrain heights and the surface with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/terrain_surface.hpp"

#include <doctest/doctest.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{

using amber::formats::STerrain;
using amber::formats::STerrainSquare;
using amber::formats::STerrainValue;

// A grid of uGridSize steps with the same length in world units, the base height
// 100 steps of 0.5 units, and no nodes.
STerrain MakeTerrain(std::uint32_t uGridSize)
{
    STerrain terrain;
    terrain.uGridSize = uGridSize;
    terrain.flWidth = static_cast<float>(uGridSize);
    terrain.flHeightStep = 0.5F;
    terrain.uBaseHeight = 100;
    return terrain;
}

void AddNode(STerrain& terrain, const STerrainSquare& square, const STerrainValue& lower, const STerrainValue& centre,
             const STerrainValue& left)
{
    terrain.vecNodes.push_back({square, 8, 0, {lower, centre, left}});
}

void AddQuarters(std::vector<STerrainSquare>& vecSquares, const STerrainSquare& square)
{
    const std::uint32_t uHalf = square.uSize / 2;
    vecSquares.push_back({square.uX, square.uY, uHalf});
    vecSquares.push_back({square.uX + uHalf, square.uY, uHalf});
    vecSquares.push_back({square.uX + uHalf, square.uY + uHalf, uHalf});
    vecSquares.push_back({square.uX, square.uY + uHalf, uHalf});
}

constexpr STerrainValue NONE = {0, false};

// The height of every vertex place of the mesh. Fails if a place has two heights,
// which would be a crack.
std::map<std::pair<float, float>, float> CollectHeights(const amber::SMesh& mesh)
{
    std::map<std::pair<float, float>, float> heights;
    for (const amber::SMeshVertex& vertex : mesh.vecVertices)
    {
        const auto [it, bNew] = heights.try_emplace({vertex.position.flX, vertex.position.flY}, vertex.position.flZ);
        if (!bNew)
        {
            CHECK(it->second == doctest::Approx(vertex.position.flZ));
        }
    }
    return heights;
}

} // namespace

TEST_CASE("without values all points have the base height")
{
    const STerrain terrain = MakeTerrain(8);
    amber::CTerrainHeights heights(terrain);
    CHECK(heights.Get(0, 0) == doctest::Approx(50.0));
    CHECK(heights.Get(5, 3) == doctest::Approx(50.0));
    CHECK(heights.Get(7, 7) == doctest::Approx(50.0));
}

TEST_CASE("a centre value lowers the ends of its diagonal and raises its centre")
{
    STerrain terrain = MakeTerrain(4);
    AddNode(terrain, {0, 0, 4}, NONE, {8, false}, NONE);
    amber::CTerrainHeights heights(terrain);
    // The value is 4 units. Only the end (0, 0) of the diagonal of the root lies in
    // the grid; it loses half of the value.
    CHECK(heights.Get(0, 0) == doctest::Approx(48.0));
    // The other end is taken as high as (0, 0).
    CHECK(heights.Get(2, 2) == doctest::Approx(52.0));
    CHECK(heights.Get(2, 0) == doctest::Approx(48.0));
}

TEST_CASE("an edge value lowers the ends of its edge and raises its middle")
{
    STerrain terrain = MakeTerrain(4);
    AddNode(terrain, {0, 0, 4}, {8, true}, NONE, NONE);
    amber::CTerrainHeights heights(terrain);
    // The value is -4 units. The end at x = 0 loses a quarter of it.
    CHECK(heights.Get(0, 0) == doctest::Approx(51.0));
    CHECK(heights.Get(2, 0) == doctest::Approx(47.0));
}

TEST_CASE("inside the area the ends lose an eighth of a value")
{
    STerrain terrain = MakeTerrain(8);
    // The sum of the square numbers (1, 1) is even: the diagonal rises.
    AddNode(terrain, {2, 2, 2}, NONE, {16, false}, NONE);
    amber::CTerrainHeights heights(terrain);
    CHECK(heights.Get(2, 2) == doctest::Approx(49.0));
    CHECK(heights.Get(4, 4) == doctest::Approx(49.0));
    CHECK(heights.Get(4, 2) == doctest::Approx(50.0));
    CHECK(heights.Get(2, 4) == doctest::Approx(50.0));
    CHECK(heights.Get(3, 3) == doctest::Approx(57.0));
    // The middle of the lower edge lies between a lowered and another corner.
    CHECK(heights.Get(3, 2) == doctest::Approx(49.5));
}

TEST_CASE("the diagonal of the next square falls")
{
    STerrain terrain = MakeTerrain(8);
    AddNode(terrain, {4, 2, 2}, NONE, {16, false}, NONE);
    amber::CTerrainHeights heights(terrain);
    CHECK(heights.Get(4, 4) == doctest::Approx(49.0));
    CHECK(heights.Get(6, 2) == doctest::Approx(49.0));
    CHECK(heights.Get(4, 2) == doctest::Approx(50.0));
    CHECK(heights.Get(6, 4) == doctest::Approx(50.0));
}

TEST_CASE("each leaf becomes two triangles along its diagonal")
{
    STerrain terrain = MakeTerrain(8);
    AddQuarters(terrain.vecLeaves, {0, 0, 8});
    std::string strError;
    const auto surface = amber::BuildTerrainSurface(terrain, strError);
    REQUIRE(surface.has_value());
    CHECK(surface->mesh.vecVertices.size() == 8 * 3);
    REQUIRE(surface->mesh.vecParts.size() == 1);
    CHECK(surface->mesh.vecParts[0].uVertexCount == surface->mesh.vecVertices.size());
    CHECK(surface->vecLines.size() == 4 * 4 * 2);
    for (const amber::SMeshVertex& vertex : surface->mesh.vecVertices)
    {
        CHECK(vertex.position.flZ == doctest::Approx(50.0F));
        CHECK(vertex.normal.flZ > 0.9F);
    }
}

TEST_CASE("corners on the upper border take heights from further inwards")
{
    STerrain terrain = MakeTerrain(16);
    std::vector<STerrainSquare> vecQuarters;
    AddQuarters(vecQuarters, {0, 0, 16});
    for (const STerrainSquare& quarter : vecQuarters)
    {
        AddQuarters(terrain.vecLeaves, quarter);
    }
    // Raises the point (8, 8) of the grid, two leaf sizes inside the corner.
    AddNode(terrain, {0, 0, 16}, NONE, {16, false}, NONE);
    std::string strError;
    const auto surface = amber::BuildTerrainSurface(terrain, strError);
    REQUIRE(surface.has_value());
    const auto heights = CollectHeights(surface->mesh);
    CHECK(heights.at({8.0F, 8.0F}) == doctest::Approx(54.0F));
    CHECK(heights.at({16.0F, 16.0F}) == doctest::Approx(54.0F));
    CHECK(heights.at({16.0F, 8.0F}) == doctest::Approx(heights.at({8.0F, 8.0F})));
}

TEST_CASE("a large leaf beside smaller ones is quartered, without cracks")
{
    STerrain terrain = MakeTerrain(16);
    // The lower left quarter is divided twice, the other quarters are leaves.
    AddNode(terrain, {0, 0, 16}, NONE, {40, false}, NONE);
    AddNode(terrain, {0, 0, 8}, {20, false}, {30, true}, {10, false});
    AddNode(terrain, {4, 0, 4}, {12, true}, {24, false}, {36, false});
    AddQuarters(terrain.vecLeaves, {4, 0, 4});
    terrain.vecLeaves.insert(terrain.vecLeaves.end(), {{0, 0, 4}, {4, 4, 4}, {0, 4, 4}});
    terrain.vecLeaves.insert(terrain.vecLeaves.end(), {{8, 0, 8}, {8, 8, 8}, {0, 8, 8}});
    std::string strError;
    const auto surface = amber::BuildTerrainSurface(terrain, strError);
    REQUIRE(surface.has_value());
    const auto heights = CollectHeights(surface->mesh);
    // The centre of the leaf right of the divided quarter, and of the one above it.
    CHECK(heights.contains({12.0F, 4.0F}));
    CHECK(heights.contains({4.0F, 12.0F}));
    // The leaf at the upper right has no divided neighbour. Its two halves are fans
    // around the middle of its diagonal, which stays on that diagonal.
    CHECK(heights.at({12.0F, 12.0F}) ==
          doctest::Approx((heights.at({8.0F, 8.0F}) + heights.at({16.0F, 16.0F})) / 2.0F));
    // A corner of the small leaves lies on the side of a larger one.
    CHECK(heights.contains({4.0F, 2.0F}));
    // No side of a triangle has a vertex of another one in its middle, so that
    // neighbours share all their vertices.
    for (std::size_t i = 0; i + 2 < surface->mesh.vecVertices.size(); i += 3)
    {
        for (std::size_t uCorner = 0; uCorner < 3; ++uCorner)
        {
            const amber::SVector3 a = surface->mesh.vecVertices[i + uCorner].position;
            const amber::SVector3 b = surface->mesh.vecVertices[i + (uCorner + 1) % 3].position;
            CHECK_FALSE(heights.contains({(a.flX + b.flX) / 2.0F, (a.flY + b.flY) / 2.0F}));
        }
    }
    // Every part of the area is covered.
    const amber::CMeshHeights ground(surface->mesh);
    for (int iY = 0; iY < 32; ++iY)
    {
        for (int iX = 0; iX < 32; ++iX)
        {
            CHECK(
                ground.Find(0.25F + static_cast<float>(iX) * 0.5F, 0.25F + static_cast<float>(iY) * 0.5F).has_value());
        }
    }
}
TEST_CASE("vertices at one place share a normal")
{
    // The raised centre makes the triangles around it lean differently.
    STerrain terrain = MakeTerrain(8);
    AddNode(terrain, {2, 2, 2}, NONE, {16, false}, NONE);
    AddQuarters(terrain.vecLeaves, {0, 0, 8});
    terrain.vecLeaves.erase(terrain.vecLeaves.begin());
    AddQuarters(terrain.vecLeaves, {0, 0, 4});
    std::string strError;
    const auto surface = amber::BuildTerrainSurface(terrain, strError);
    REQUIRE(surface.has_value());

    std::map<std::pair<float, float>, amber::SVector3> normals;
    bool bLeans = false;
    for (const amber::SMeshVertex& vertex : surface->mesh.vecVertices)
    {
        CHECK(amber::Length(vertex.normal) == doctest::Approx(1.0F));
        CHECK(vertex.normal.flZ > 0.0F);
        bLeans = bLeans || vertex.normal.flZ < 0.99F;
        const auto [it, bNew] = normals.try_emplace({vertex.position.flX, vertex.position.flY}, vertex.normal);
        CHECK(it->second.flX == vertex.normal.flX);
        CHECK(it->second.flY == vertex.normal.flY);
        CHECK(it->second.flZ == vertex.normal.flZ);
    }
    CHECK(bLeans);
}

TEST_CASE("pieces of a draped mesh take the normals of the ground")
{
    // One triangle whose corners lean in different directions.
    amber::SMesh ground;
    ground.vecVertices = {{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {}},
                          {{8.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {}},
                          {{0.0F, 8.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {}}};
    // The middle between the first two corners is one of its own.
    amber::SMesh flat;
    flat.vecVertices = {{{0.0F, 0.0F, 0.0F}, {}, {}}, {{4.0F, 0.0F, 0.0F}, {}, {}}, {{0.0F, 4.0F, 0.0F}, {}, {}}};
    flat.vecParts = {{0, 0, 3}};
    const amber::SMatrix4 identity = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    const std::vector<amber::SDrapedInstance> vecInstances = {{identity, 0.5F}};

    const amber::SMesh result = amber::DrapeMesh(flat, vecInstances, amber::CMeshHeights(ground));

    REQUIRE(result.vecVertices.size() == 3);
    for (const amber::SMeshVertex& vertex : result.vecVertices)
    {
        // Shares of the corners at the point, then scaled to the length 1.
        const float flX = vertex.position.flX / 8.0F;
        const float flY = vertex.position.flY / 8.0F;
        const amber::SVector3 expected = amber::Normalize({flX, flY, 1.0F - flX - flY});
        CHECK(vertex.normal.flX == doctest::Approx(expected.flX));
        CHECK(vertex.normal.flY == doctest::Approx(expected.flY));
        CHECK(vertex.normal.flZ == doctest::Approx(expected.flZ));
    }
}

TEST_CASE("flat meshes are cut along the ground and lie on it")
{
    // Two triangles with a ridge along their common edge.
    amber::SMesh ground;
    ground.vecVertices = {{{0.0F, 0.0F, 0.0F}, {}, {}},   {{20.0F, 0.0F, 10.0F}, {}, {}},
                          {{0.0F, 20.0F, 10.0F}, {}, {}}, {{20.0F, 0.0F, 10.0F}, {}, {}},
                          {{20.0F, 20.0F, 0.0F}, {}, {}}, {{0.0F, 20.0F, 10.0F}, {}, {}}};
    // Reaches over the ridge, with texture coordinates equal to x / 16 and y / 16.
    amber::SMesh flat;
    flat.vecVertices = {{{2.0F, 2.0F, 0.0F}, {}, {0.125F, 0.125F}},
                        {{18.0F, 2.0F, 0.0F}, {}, {1.125F, 0.125F}},
                        {{2.0F, 18.0F, 0.0F}, {}, {0.125F, 1.125F}},
                        // A second triangle over the middle of the ridge.
                        {{6.0F, 6.0F, 0.0F}, {}, {0.375F, 0.375F}},
                        {{18.0F, 10.0F, 0.0F}, {}, {1.125F, 0.625F}},
                        {{10.0F, 18.0F, 0.0F}, {}, {0.625F, 1.125F}}};
    flat.vecParts = {{2, 0, 6}};
    const amber::SMatrix4 identity = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    const std::vector<amber::SDrapedInstance> vecInstances = {{identity, 0.5F}};
    const amber::CMeshHeights heights(ground);

    const amber::SMesh result = amber::DrapeMesh(flat, vecInstances, heights);

    REQUIRE(result.vecParts.size() == 1);
    CHECK(result.vecParts[0].uMaterialSlot == 2);
    CHECK(result.vecParts[0].uVertexCount == result.vecVertices.size());
    REQUIRE(result.vecVertices.size() > 6);
    float flArea = 0.0F;
    for (std::size_t i = 0; i + 2 < result.vecVertices.size(); i += 3)
    {
        const amber::SVector3 a = result.vecVertices[i].position;
        const amber::SVector3 b = result.vecVertices[i + 1].position;
        const amber::SVector3 c = result.vecVertices[i + 2].position;
        flArea += ((b.flX - a.flX) * (c.flY - a.flY) - (b.flY - a.flY) * (c.flX - a.flX)) / 2.0F;
        // Not only the corners but also the middle of every piece lies on the ground.
        const amber::SVector3 middle = (a + b + c) * (1.0F / 3.0F);
        const auto below = heights.Find(middle.flX, middle.flY);
        REQUIRE(below.has_value());
        CHECK(middle.flZ == doctest::Approx(*below + 0.5F));
    }
    // Nothing is lost, and the faces still turn the same way.
    CHECK(flArea == doctest::Approx(128.0F + 64.0F));
    for (const amber::SMeshVertex& vertex : result.vecVertices)
    {
        CHECK(vertex.textureCoordinate.flX == doctest::Approx(vertex.position.flX / 16.0F));
        CHECK(vertex.textureCoordinate.flY == doctest::Approx(vertex.position.flY / 16.0F));
    }
}

TEST_CASE("a flat mesh beside the ground stays where it is")
{
    amber::SMesh ground;
    ground.vecVertices = {{{0.0F, 0.0F, 0.0F}, {}, {}}, {{4.0F, 0.0F, 0.0F}, {}, {}}, {{0.0F, 4.0F, 0.0F}, {}, {}}};
    amber::SMesh flat;
    flat.vecVertices = {{{10.0F, 10.0F, 7.0F}, {}, {}}, {{12.0F, 10.0F, 7.0F}, {}, {}}, {{10.0F, 12.0F, 7.0F}, {}, {}}};
    flat.vecParts = {{0, 0, 3}};
    const amber::SMatrix4 identity = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    const std::vector<amber::SDrapedInstance> vecInstances = {{identity, 0.5F}};

    const amber::SMesh result = amber::DrapeMesh(flat, vecInstances, amber::CMeshHeights(ground));

    REQUIRE(result.vecVertices.size() == 3);
    CHECK(result.vecVertices[0].position.flZ == 7.0F);
}

TEST_CASE("a terrain without a grid has no surface")
{
    std::string strError;
    CHECK_FALSE(amber::BuildTerrainSurface(MakeTerrain(1), strError).has_value());
    CHECK(strError == "the terrain has no usable grid");
}
