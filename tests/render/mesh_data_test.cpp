/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data_test.cpp
 * Purpose: Tests of the triangulation of both kinds of models.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/triangle_model.hpp"
#include "render/mesh_data.hpp"

#include <doctest/doctest.h>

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
