/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    picking_test.cpp
 * Purpose: Tests of the intersection of rays with spheres and triangles.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/picking.hpp"

#include <doctest/doctest.h>

TEST_CASE("a ray hits the nearest triangle in front of it")
{
    // Two triangles in the planes z = 0 and z = 2.
    amber::SMesh mesh;
    for (const float flZ : {0.0F, 2.0F})
    {
        mesh.vecVertices.insert(
            mesh.vecVertices.end(),
            {{{0.0F, 0.0F, flZ}, {}, {}}, {{4.0F, 0.0F, flZ}, {}, {}}, {{0.0F, 4.0F, flZ}, {}, {}}});
    }
    // Moves the mesh one unit up.
    const amber::SMatrix4 up = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1}};

    const auto distance = amber::HitMesh(mesh, up, {{1.0F, 1.0F, 10.0F}, {0.0F, 0.0F, -1.0F}});
    REQUIRE(distance.has_value());
    CHECK(*distance == doctest::Approx(7.0F));

    CHECK_FALSE(amber::HitMesh(mesh, up, {{3.0F, 3.0F, 10.0F}, {0.0F, 0.0F, -1.0F}}).has_value());
    CHECK_FALSE(amber::HitMesh(mesh, up, {{1.0F, 1.0F, 10.0F}, {0.0F, 0.0F, 1.0F}}).has_value());
}

TEST_CASE("a ray passes spheres in front of it")
{
    const amber::SRay ray = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}};
    CHECK(amber::PassesSphere(ray, {5.0F, 0.5F, 0.0F}, 1.0F));
    CHECK(amber::PassesSphere(ray, {-0.5F, 0.0F, 0.0F}, 1.0F));
    CHECK_FALSE(amber::PassesSphere(ray, {5.0F, 2.0F, 0.0F}, 1.0F));
    CHECK_FALSE(amber::PassesSphere(ray, {-5.0F, 0.0F, 0.0F}, 1.0F));
}
