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

#include <cstddef>
#include <cstdint>
#include <vector>

namespace amber
{

namespace formats
{
struct SGeometry;
struct SMapping;
struct STriangleModel;
} // namespace formats

struct SMeshVertex
{
    SVector3 position;
    SVector3 normal;
    SVector2 textureCoordinate;
};

// Consecutive vertices that use the same slot of the material.
struct SMeshPart
{
    std::uint32_t uMaterialSlot;
    std::size_t uFirstVertex;
    std::size_t uVertexCount;
};

struct SMesh
{
    // Three per triangle, ordered by material slot.
    std::vector<SMeshVertex> vecVertices;
    // Together they cover all vertices.
    std::vector<SMeshPart> vecParts;
};

// Sphere around the center of the bounding box that contains all vertices.
struct SBounds
{
    SVector3 center;
    float flRadius;
};

// Every face is split into a fan, which is correct for convex polygons.
SMesh BuildMesh(const formats::SGeometry& geometry);

// Uses the corner normals. Where one has length 0, the face normal replaces it.
// Texture coordinates and slots come from the mapping; pMapping may be nullptr.
// A mapping that does not fit the model is ignored.
SMesh BuildMesh(const formats::STriangleModel& model, const formats::SMapping* pMapping);

SBounds ComputeBounds(const std::vector<SMeshVertex>& vecVertices);

// True if all texture coordinates of a part lie from 0 to 1, so that its texture
// is shown at most once. The part has to belong to the mesh.
bool StaysInsideTexture(const SMesh& mesh, const SMeshPart& part);

} // namespace amber
