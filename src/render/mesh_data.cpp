/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data.cpp
 * Purpose: Triangulation of the two kinds of models, grouped by material slot.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/mesh_data.hpp"

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/triangle_model.hpp"

#include <algorithm>
#include <map>

namespace amber
{

namespace
{

// Vertices of one material slot each, in the order of the slots.
using SlotVertices = std::map<std::uint32_t, std::vector<SMeshVertex>>;

SMesh Join(const SlotVertices& slots)
{
    SMesh mesh;
    for (const auto& [uSlot, vecVertices] : slots)
    {
        mesh.vecParts.push_back({uSlot, mesh.vecVertices.size(), vecVertices.size()});
        mesh.vecVertices.insert(mesh.vecVertices.end(), vecVertices.begin(), vecVertices.end());
    }
    return mesh;
}

} // namespace

SMesh BuildMesh(const formats::SGeometry& geometry)
{
    SlotVertices slots;
    for (const formats::SGeometryFace& face : geometry.vecFaces)
    {
        // The parser has validated all references.
        const auto Corner = [&](std::uint32_t uCorner)
        {
            const formats::SGeometryVertex& vertex =
                geometry.vecVertices[geometry.vecIndices[face.uFirstIndex + uCorner]];
            return SMeshVertex{geometry.vecPoints[vertex.uPoint], vertex.normal, vertex.textureCoordinate};
        };
        for (std::uint32_t i = 2; i < face.uCornerCount; ++i)
        {
            std::vector<SMeshVertex>& vecVertices = slots[face.uMaterialSlot];
            vecVertices.push_back(Corner(0));
            vecVertices.push_back(Corner(i - 1));
            vecVertices.push_back(Corner(i));
        }
    }
    return Join(slots);
}

SMesh BuildMesh(const formats::STriangleModel& model, const formats::SMapping* pMapping)
{
    // The short form of a mapping has no triangles.
    const bool bMapped = pMapping != nullptr && pMapping->vecIndices.size() == model.vecIndices.size() &&
                         pMapping->vecMaterialSlots.size() == model.vecIndices.size() / 3;

    SlotVertices slots;
    for (std::size_t i = 0; i < model.vecIndices.size(); ++i)
    {
        // The parser has validated the indices and matched the list sizes.
        SVector3 normal = model.vecCornerNormals[i];
        if (Length(normal) == 0.0F)
        {
            normal = model.vecFaceNormals[i / 3];
        }
        SVector2 textureCoordinate = {0.0F, 0.0F};
        // A mapping without coordinates stores zero indices only.
        if (bMapped && !pMapping->vecTextureCoordinates.empty())
        {
            textureCoordinate = pMapping->vecTextureCoordinates[pMapping->vecIndices[i]];
        }
        const std::uint32_t uSlot = bMapped ? pMapping->vecMaterialSlots[i / 3] : 0;
        slots[uSlot].push_back({model.vecPoints[model.vecIndices[i]], normal, textureCoordinate});
    }
    return Join(slots);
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

bool StaysInsideTexture(const SMesh& mesh, const SMeshPart& part)
{
    // The coordinates are stored with small rounding errors around 0 and 1.
    constexpr float TOLERANCE = 1e-3F;
    const auto IsInside = [](float flValue) { return flValue >= -TOLERANCE && flValue <= 1.0F + TOLERANCE; };
    const auto first = mesh.vecVertices.begin() + static_cast<std::ptrdiff_t>(part.uFirstVertex);
    return std::all_of(first, first + static_cast<std::ptrdiff_t>(part.uVertexCount), [&](const SMeshVertex& vertex)
                       { return IsInside(vertex.textureCoordinate.flX) && IsInside(vertex.textureCoordinate.flY); });
}

} // namespace amber
