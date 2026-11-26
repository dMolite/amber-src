/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data.hpp
 * Purpose: Turns a parsed model into triangles the GPU can draw. Pure data
 *          conversion without any graphics calls.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"

#include <vector>

namespace amber
{

namespace formats
{
struct SGeometry;
struct STriangleModel;
} // namespace formats

struct SMeshVertex
{
    SVector3 position;
    SVector3 normal;
};

// Sphere around the center of the bounding box that contains all vertices.
struct SBounds
{
    SVector3 center;
    float flRadius;
};

// Three vertices per triangle. Every face is split into a fan, which is correct
// for convex polygons.
std::vector<SMeshVertex> BuildTriangles(const formats::SGeometry& geometry);

// Uses the corner normals. Where one has length 0, the face normal replaces it.
std::vector<SMeshVertex> BuildTriangles(const formats::STriangleModel& model);

SBounds ComputeBounds(const std::vector<SMeshVertex>& vecVertices);

} // namespace amber
