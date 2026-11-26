/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data.cpp
 * Purpose: Triangulation of polygon models.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/mesh_data.hpp"

#include "formats/geometry.hpp"
#include "formats/triangle_model.hpp"

#include <algorithm>
#include <cstddef>

namespace amber
{

std::vector<SMeshVertex> BuildTriangles(const formats::SGeometry& geometry)
{
    std::vector<SMeshVertex> vecVertices;
    for (const formats::SGeometryFace& face : geometry.vecFaces)
    {
        // The parser has validated all references.
        const auto Corner = [&](std::uint32_t uCorner)
        {
            const formats::SGeometryVertex& vertex =
                geometry.vecVertices[geometry.vecIndices[face.uFirstIndex + uCorner]];
            return SMeshVertex{geometry.vecPoints[vertex.uPoint], vertex.normal};
        };
        for (std::uint32_t i = 2; i < face.uCornerCount; ++i)
        {
            vecVertices.push_back(Corner(0));
            vecVertices.push_back(Corner(i - 1));
            vecVertices.push_back(Corner(i));
        }
    }
    return vecVertices;
}

std::vector<SMeshVertex> BuildTriangles(const formats::STriangleModel& model)
{
    std::vector<SMeshVertex> vecVertices;
    vecVertices.reserve(model.vecIndices.size());
    for (std::size_t i = 0; i < model.vecIndices.size(); ++i)
    {
        // The parser has validated the indices and matched the list sizes.
        SVector3 normal = model.vecCornerNormals[i];
        if (Length(normal) == 0.0F)
        {
            normal = model.vecFaceNormals[i / 3];
        }
        vecVertices.push_back({model.vecPoints[model.vecIndices[i]], normal});
    }
    return vecVertices;
}

SBounds ComputeBounds(const std::vector<SMeshVertex>& vecVertices)
{
    if (vecVertices.empty())
    {
        return {{0.0F, 0.0F, 0.0F}, 0.0F};
    }

    SVector3 minimum = vecVertices.front().position;
    SVector3 maximum = minimum;
    for (const SMeshVertex& vertex : vecVertices)
    {
        const SVector3& p = vertex.position;
        minimum = {std::min(minimum.flX, p.flX), std::min(minimum.flY, p.flY), std::min(minimum.flZ, p.flZ)};
        maximum = {std::max(maximum.flX, p.flX), std::max(maximum.flY, p.flY), std::max(maximum.flZ, p.flZ)};
    }

    SBounds bounds = {(minimum + maximum) * 0.5F, 0.0F};
    for (const SMeshVertex& vertex : vecVertices)
    {
        bounds.flRadius = std::max(bounds.flRadius, Length(vertex.position - bounds.center));
    }
    return bounds;
}

} // namespace amber
