/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data.hpp
 * Purpose: Turns a parsed model into triangles the GPU can draw, and boxes
 *          into lines. Pure data conversion without any graphics calls.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/matrix.hpp"
#include "math/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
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

// A box with its sides along the axes.
struct SBox
{
    SVector3 minimum;
    SVector3 maximum;
};

// The box around all vertices; at the origin without any.
SBox ComputeBox(std::span<const SMeshVertex> vertices);

// The box around all vertices moved by transform; at the origin without any.
SBox ComputeBox(std::span<const SMeshVertex> vertices, const SMatrix4& transform);

// True if the boxes share a point or come closer than flMargin.
bool BoxesOverlap(const SBox& a, const SBox& b, float flMargin);

// Groups parts so that each group can be drawn at once, for overlays, where
// the later of two triangles wins. vecLooks gives each part a number; only
// parts with the same number share a group. Parts whose boxes overlap keep
// their order, all others may swap. Returns the groups in the order of
// drawing, each with its parts in order; together they hold every part once.
std::vector<std::vector<std::size_t>> GroupOverlayParts(std::span<const SBox> boxes,
                                                        std::span<const std::size_t> looks);

// The box if the points are exactly its 8 corners, each within flTolerance;
// otherwise nothing.
std::optional<SBox> FindCornerBox(const std::vector<SVector3>& vecPoints, float flTolerance);

// Appends the 12 edges of box as lines, two points each, its corners moved by
// transform.
void AppendBoxEdges(const SBox& box, const SMatrix4& transform, std::vector<SVector3>& vecLines);

// Appends a cross of three lines along the axes, flSize long, at every point,
// moved by transform.
void AppendCrosses(const std::vector<SVector3>& vecPoints, float flSize, const SMatrix4& transform,
                   std::vector<SVector3>& vecLines);

// True if all texture coordinates of a part lie from 0 to 1, so that its texture
// is shown at most once. The part has to belong to the mesh.
bool StaysInsideTexture(const SMesh& mesh, const SMeshPart& part);

} // namespace amber
