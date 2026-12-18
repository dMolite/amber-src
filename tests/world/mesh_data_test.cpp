/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data_test.cpp
 * Purpose: Tests of the triangulation of both kinds of models, of the
 *          boxes around them and of the groups of overlay parts.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/triangle_model.hpp"
#include "world/mesh_data.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

namespace
{

// Two triangles that share their first point.
amber::formats::STriangleModel MakeTriangleModel()
{
    amber::formats::STriangleModel model;
    model.vecPoints = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    model.vecIndices = {0, 1, 2, 0, 2, 3};
    model.vecFaceNormals = {{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}};
    model.vecCornerNormals.assign(6, {0.0F, 0.0F, 0.0F});
    return model;
}

} // namespace

TEST_CASE("a square face becomes two triangles")
{
    amber::formats::SGeometry geometry;
    geometry.vecPoints = {{0.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {2.0F, 2.0F, 0.0F}, {0.0F, 2.0F, 0.0F}};
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        geometry.vecVertices.push_back({i, {0.0F, 0.0F, 1.0F}, {0.25F * static_cast<float>(i), 0.5F}, {0, 0}});
        geometry.vecIndices.push_back(i);
    }
    geometry.vecFaces.push_back({4, 0, {0.0F, 0.0F, 1.0F}, 0.0F, 0});

    const amber::SMesh mesh = amber::BuildMesh(geometry);
    const auto& vecTriangles = mesh.vecVertices;
    REQUIRE(vecTriangles.size() == 6);
    CHECK(vecTriangles[0].position.flX == 0.0F);
    CHECK(vecTriangles[2].position.flY == 2.0F);
    // The second triangle starts at the first corner again.
    CHECK(vecTriangles[3].position.flX == 0.0F);
    CHECK(vecTriangles[5].position.flY == 2.0F);
    CHECK(vecTriangles[5].normal.flZ == 1.0F);
    CHECK(vecTriangles[5].textureCoordinate.flX == 0.75F);
    REQUIRE(mesh.vecParts.size() == 1);
    CHECK(mesh.vecParts[0].uVertexCount == 6);

    const amber::SBounds bounds = amber::ComputeBounds(vecTriangles);
    CHECK(bounds.center.flX == 1.0F);
    CHECK(bounds.center.flY == 1.0F);
    CHECK(bounds.flRadius == doctest::Approx(1.41421F));
}

TEST_CASE("faces are grouped by their material slot")
{
    amber::formats::SGeometry geometry;
    geometry.vecPoints = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {1.0F, 1.0F, 0.0F}};
    for (std::uint32_t i = 0; i < 3; ++i)
    {
        geometry.vecVertices.push_back({i, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F}, {0, 0}});
        geometry.vecIndices.push_back(i);
    }
    for (const std::uint32_t uSlot : {2U, 0U, 2U})
    {
        geometry.vecFaces.push_back({3, 0, {0.0F, 0.0F, 1.0F}, 0.0F, uSlot});
    }

    const amber::SMesh mesh = amber::BuildMesh(geometry);
    REQUIRE(mesh.vecParts.size() == 2);
    CHECK(mesh.vecParts[0].uMaterialSlot == 0);
    CHECK(mesh.vecParts[0].uVertexCount == 3);
    CHECK(mesh.vecParts[1].uMaterialSlot == 2);
    CHECK(mesh.vecParts[1].uFirstVertex == 3);
    CHECK(mesh.vecParts[1].uVertexCount == 6);
}

TEST_CASE("a triangle model takes coordinates and slots from its mapping")
{
    amber::formats::SMapping mapping;
    mapping.vecTextureCoordinates = {{0.0F, 0.0F}, {1.0F, 0.5F}};
    mapping.vecIndices = {0, 1, 0, 1, 1, 1};
    mapping.vecMaterialSlots = {1, 0};

    const amber::SMesh mesh = amber::BuildMesh(MakeTriangleModel(), &mapping);
    REQUIRE(mesh.vecParts.size() == 2);
    // The second triangle has the smaller slot and comes first.
    CHECK(mesh.vecVertices[0].textureCoordinate.flX == 1.0F);
    CHECK(mesh.vecVertices[3].textureCoordinate.flX == 0.0F);
    CHECK(mesh.vecVertices[4].textureCoordinate.flY == 0.5F);
    // Normals of length 0 are replaced by the face normal.
    CHECK(mesh.vecVertices[0].normal.flZ == 1.0F);
}

TEST_CASE("a triangle model ignores a mapping that does not fit")
{
    amber::formats::SMapping mapping;
    mapping.vecTextureCoordinates = {{1.0F, 1.0F}};
    mapping.vecIndices = {0, 0, 0};
    mapping.vecMaterialSlots = {3};

    for (const amber::formats::SMapping* pMapping : {static_cast<amber::formats::SMapping*>(nullptr), &mapping})
    {
        const amber::SMesh mesh = amber::BuildMesh(MakeTriangleModel(), pMapping);
        REQUIRE(mesh.vecParts.size() == 1);
        CHECK(mesh.vecParts[0].uMaterialSlot == 0);
        CHECK(mesh.vecVertices[0].textureCoordinate.flX == 0.0F);
    }
}

TEST_CASE("only a part with coordinates beyond 0 to 1 shows its texture repeated")
{
    // Two parts of one triangle each.
    amber::SMesh mesh;
    mesh.vecVertices = {{{}, {}, {0.0F, 0.0F}}, {{}, {}, {1.0F, -0.00001F}}, {{}, {}, {1.00001F, 1.0F}},
                        {{}, {}, {0.0F, 0.0F}}, {{}, {}, {2.0F, 0.0F}},      {{}, {}, {0.0F, 1.0F}}};
    mesh.vecParts = {{0, 0, 3}, {1, 3, 3}};

    CHECK(amber::StaysInsideTexture(mesh, mesh.vecParts[0]));
    CHECK_FALSE(amber::StaysInsideTexture(mesh, mesh.vecParts[1]));

    // Also below 0 and along the other direction.
    mesh.vecVertices[4].textureCoordinate = {0.5F, -0.5F};
    CHECK_FALSE(amber::StaysInsideTexture(mesh, mesh.vecParts[1]));
}

TEST_CASE("a model without faces has no triangles and empty bounds")
{
    const amber::SMesh mesh = amber::BuildMesh(amber::formats::SGeometry{});
    CHECK(mesh.vecVertices.empty());
    CHECK(mesh.vecParts.empty());
    CHECK(amber::ComputeBounds(mesh.vecVertices).flRadius == 0.0F);
}

TEST_CASE("the box around the vertices")
{
    const std::vector<amber::SMeshVertex> vecVertices = {
        {{1.0F, -2.0F, 0.5F}, {}, {}}, {{-1.0F, 3.0F, 0.0F}, {}, {}}, {{0.0F, 0.0F, -4.0F}, {}, {}}};
    const amber::SBox box = amber::ComputeBox(vecVertices);
    CHECK(box.minimum.flX == -1.0F);
    CHECK(box.minimum.flY == -2.0F);
    CHECK(box.minimum.flZ == -4.0F);
    CHECK(box.maximum.flX == 1.0F);
    CHECK(box.maximum.flY == 3.0F);
    CHECK(box.maximum.flZ == 0.5F);
}

TEST_CASE("extra points form a box only if they are its 8 corners")
{
    // The corners in a mixed order, with a small rounding error.
    std::vector<amber::SVector3> vecPoints = {{1, 1, 1},  {-1, -1, -1}, {1, -1, 1},  {-1, 1, -1},
                                              {1, 1, -1}, {-1, -1, 1},  {1, -1, -1}, {-1, 1, 1.0005F}};
    const std::optional<amber::SBox> box = amber::FindCornerBox(vecPoints, 0.001F);
    REQUIRE(box.has_value());
    CHECK(box->minimum.flX == -1.0F);
    CHECK(box->maximum.flZ == 1.0005F);

    // A slanted side: one corner moved inwards.
    vecPoints[0] = {0.5F, 1.0F, 1.0F};
    CHECK_FALSE(amber::FindCornerBox(vecPoints, 0.001F).has_value());

    // Not 8 points.
    vecPoints.pop_back();
    CHECK_FALSE(amber::FindCornerBox(vecPoints, 0.001F).has_value());
    CHECK_FALSE(amber::FindCornerBox({}, 0.001F).has_value());
}

TEST_CASE("a box has 12 edges along the axes")
{
    const amber::SBox box = {{0.0F, 0.0F, 0.0F}, {1.0F, 2.0F, 3.0F}};
    std::vector<amber::SVector3> vecLines;
    amber::AppendBoxEdges(box, amber::IDENTITY, vecLines);
    REQUIRE(vecLines.size() == 24);

    int iAlongX = 0;
    int iAlongY = 0;
    int iAlongZ = 0;
    for (std::size_t i = 0; i < vecLines.size(); i += 2)
    {
        const amber::SVector3 edge = vecLines[i + 1] - vecLines[i];
        iAlongX += edge.flX == 1.0F && edge.flY == 0.0F && edge.flZ == 0.0F ? 1 : 0;
        iAlongY += edge.flX == 0.0F && edge.flY == 2.0F && edge.flZ == 0.0F ? 1 : 0;
        iAlongZ += edge.flX == 0.0F && edge.flY == 0.0F && edge.flZ == 3.0F ? 1 : 0;
    }
    CHECK(iAlongX == 4);
    CHECK(iAlongY == 4);
    CHECK(iAlongZ == 4);
}

TEST_CASE("a cross has three lines around its point")
{
    std::vector<amber::SVector3> vecLines = {{9.0F, 9.0F, 9.0F}};
    amber::AppendCrosses({{1.0F, 2.0F, 3.0F}}, 0.5F, amber::IDENTITY, vecLines);
    // What was there stays.
    REQUIRE(vecLines.size() == 7);
    CHECK(vecLines[1].flX == 0.75F);
    CHECK(vecLines[2].flX == 1.25F);
    CHECK(vecLines[6].flZ == 3.25F);
}

namespace
{

// A flat square of side 1 at x, y.
amber::SBox Square(float flX, float flY)
{
    return {{flX, flY, 0.0F}, {flX + 1.0F, flY + 1.0F, 0.0F}};
}

} // namespace

TEST_CASE("boxes overlap where they share a point or come within the margin")
{
    CHECK(amber::BoxesOverlap(Square(0.0F, 0.0F), Square(0.5F, 0.5F), 0.0F));
    CHECK(amber::BoxesOverlap(Square(0.0F, 0.0F), Square(1.0F, 0.0F), 0.0F));
    CHECK_FALSE(amber::BoxesOverlap(Square(0.0F, 0.0F), Square(1.1F, 0.0F), 0.0F));
    CHECK(amber::BoxesOverlap(Square(0.0F, 0.0F), Square(1.1F, 0.0F), 0.2F));
    // A box a little higher still counts with the margin.
    const amber::SBox raised = {{0.5F, 0.5F, 0.01F}, {1.5F, 1.5F, 0.01F}};
    CHECK_FALSE(amber::BoxesOverlap(Square(0.0F, 0.0F), raised, 0.0F));
    CHECK(amber::BoxesOverlap(Square(0.0F, 0.0F), raised, 0.05F));
}

TEST_CASE("overlay parts that look alike and lie apart form one group")
{
    const std::vector<amber::SBox> vecBoxes = {Square(0.0F, 0.0F), Square(5.0F, 0.0F), Square(10.0F, 0.0F)};
    const std::vector<std::size_t> vecLooks = {0, 1, 0};
    const auto vecGroups = amber::GroupOverlayParts(vecBoxes, vecLooks);
    REQUIRE(vecGroups.size() == 2);
    CHECK(vecGroups[0] == std::vector<std::size_t>{0, 2});
    CHECK(vecGroups[1] == std::vector<std::size_t>{1});
}

TEST_CASE("an overlay part stays after the parts it overlaps")
{
    // The third part lies on the second, which lies on the first.
    const std::vector<amber::SBox> vecBoxes = {Square(0.0F, 0.0F), Square(0.5F, 0.0F), Square(1.0F, 0.0F)};
    const std::vector<std::size_t> vecLooks = {0, 1, 0};
    const auto vecGroups = amber::GroupOverlayParts(vecBoxes, vecLooks);
    REQUIRE(vecGroups.size() == 3);
    CHECK(vecGroups[0] == std::vector<std::size_t>{0});
    CHECK(vecGroups[1] == std::vector<std::size_t>{1});
    CHECK(vecGroups[2] == std::vector<std::size_t>{2});
}

TEST_CASE("overlapping overlay parts that look alike share a group in their order")
{
    const std::vector<amber::SBox> vecBoxes = {Square(0.0F, 0.0F), Square(0.5F, 0.0F)};
    const std::vector<std::size_t> vecLooks = {3, 3};
    const auto vecGroups = amber::GroupOverlayParts(vecBoxes, vecLooks);
    REQUIRE(vecGroups.size() == 1);
    CHECK(vecGroups[0] == std::vector<std::size_t>{0, 1});
}

TEST_CASE("an overlay part joins the first fitting group after its last overlap")
{
    // The fourth part lies on the first only, so it may join the group of the
    // second, which comes after it.
    const std::vector<amber::SBox> vecBoxes = {Square(0.0F, 0.0F), Square(5.0F, 0.0F), Square(10.0F, 0.0F),
                                               Square(0.5F, 0.0F)};
    const std::vector<std::size_t> vecLooks = {0, 1, 0, 1};
    const auto vecGroups = amber::GroupOverlayParts(vecBoxes, vecLooks);
    REQUIRE(vecGroups.size() == 2);
    CHECK(vecGroups[0] == std::vector<std::size_t>{0, 2});
    CHECK(vecGroups[1] == std::vector<std::size_t>{1, 3});
}

TEST_CASE("no overlay parts give no groups")
{
    CHECK(amber::GroupOverlayParts({}, {}).empty());
}
