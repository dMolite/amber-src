/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data_test.cpp
 * Purpose: Tests of the triangulation of polygon models.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/geometry.hpp"
#include "render/mesh_data.hpp"

#include <doctest/doctest.h>

TEST_CASE("a square face becomes two triangles")
{
    amber::formats::SGeometry geometry;
    geometry.vecPoints = {{0.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {2.0F, 2.0F, 0.0F}, {0.0F, 2.0F, 0.0F}};
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        geometry.vecVertices.push_back({i, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F}, {0, 0}});
        geometry.vecIndices.push_back(i);
    }
    geometry.vecFaces.push_back({4, 0, {0.0F, 0.0F, 1.0F}, 0.0F, 0});

    const auto vecTriangles = amber::BuildTriangles(geometry);
    REQUIRE(vecTriangles.size() == 6);
    CHECK(vecTriangles[0].position.flX == 0.0F);
    CHECK(vecTriangles[2].position.flY == 2.0F);
    // The second triangle starts at the first corner again.
    CHECK(vecTriangles[3].position.flX == 0.0F);
    CHECK(vecTriangles[5].position.flY == 2.0F);
    CHECK(vecTriangles[5].normal.flZ == 1.0F);

    const amber::SBounds bounds = amber::ComputeBounds(vecTriangles);
    CHECK(bounds.center.flX == 1.0F);
    CHECK(bounds.center.flY == 1.0F);
    CHECK(bounds.flRadius == doctest::Approx(1.41421F));
}

TEST_CASE("a model without faces has no triangles and empty bounds")
{
    const auto vecTriangles = amber::BuildTriangles({});
    CHECK(vecTriangles.empty());
    CHECK(amber::ComputeBounds(vecTriangles).flRadius == 0.0F);
}
