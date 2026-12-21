/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_data.cpp
 * Purpose: Triangulation of the two kinds of models, grouped by material slot,
 *          the boxes and lines around them, and groups of overlay parts.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/mesh_data.hpp"

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/triangle_model.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <utility>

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

SBox GrowBox(const SBox& box, const SVector3& point)
{
    const SVector3& a = box.minimum;
    const SVector3& b = box.maximum;
    return {{std::min(a.flX, point.flX), std::min(a.flY, point.flY), std::min(a.flZ, point.flZ)},
            {std::max(b.flX, point.flX), std::max(b.flY, point.flY), std::max(b.flZ, point.flZ)}};
}

// Corner i takes the maximum in X if bit 0 is set, in Y for bit 1, in Z for bit 2.
std::array<SVector3, 8> BoxCorners(const SBox& box)
{
    std::array<SVector3, 8> corners{};
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        corners[i] = {(i & 1U) != 0 ? box.maximum.flX : box.minimum.flX,
                      (i & 2U) != 0 ? box.maximum.flY : box.minimum.flY,
                      (i & 4U) != 0 ? box.maximum.flZ : box.minimum.flZ};
    }
    return corners;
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
    const SBox box = ComputeBox(vecVertices);
    SBounds bounds = {(box.minimum + box.maximum) * 0.5F, 0.0F};
    for (const SMeshVertex& vertex : vecVertices)
    {
        bounds.flRadius = std::max(bounds.flRadius, Length(vertex.position - bounds.center));
    }
    return bounds;
}

SBox ComputeBox(std::span<const SMeshVertex> vertices)
{
    if (vertices.empty())
    {
        return {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}};
    }
    SBox box = {vertices.front().position, vertices.front().position};
    for (const SMeshVertex& vertex : vertices)
    {
        box = GrowBox(box, vertex.position);
    }
    return box;
}

SBox ComputeBox(std::span<const SMeshVertex> vertices, const SMatrix4& transform)
{
    if (vertices.empty())
    {
        return {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}};
    }
    const SVector3 first = TransformPoint(transform, vertices.front().position);
    SBox box = {first, first};
    for (const SMeshVertex& vertex : vertices)
    {
        box = GrowBox(box, TransformPoint(transform, vertex.position));
    }
    return box;
}

bool BoxesOverlap(const SBox& a, const SBox& b, float flMargin)
{
    const auto Near = [flMargin](float flMinimumA, float flMaximumA, float flMinimumB, float flMaximumB)
    { return flMinimumA <= flMaximumB + flMargin && flMinimumB <= flMaximumA + flMargin; };
    return Near(a.minimum.flX, a.maximum.flX, b.minimum.flX, b.maximum.flX) &&
           Near(a.minimum.flY, a.maximum.flY, b.minimum.flY, b.maximum.flY) &&
           Near(a.minimum.flZ, a.maximum.flZ, b.minimum.flZ, b.maximum.flZ);
}

std::vector<std::vector<std::size_t>> GroupOverlayParts(std::span<const SBox> boxes, std::span<const std::size_t> looks)
{
    // Parts laid onto the terrain lie at heights that differ by rounding.
    constexpr float MARGIN = 0.05F;
    struct SGroup
    {
        std::size_t uLook;
        // Around all its parts, to pass by a group quickly.
        SBox bounds;
        std::vector<std::size_t> vecParts;
    };
    std::vector<SGroup> vecGroups;
    for (std::size_t uPart = 0; uPart < boxes.size() && uPart < looks.size(); ++uPart)
    {
        const SBox& box = boxes[uPart];
        // The part has to come after every part it overlaps, so after the last
        // group that holds one. Groups after that hold none.
        std::size_t uFirst = 0;
        for (std::size_t uGroup = vecGroups.size(); uGroup-- > 0;)
        {
            const SGroup& group = vecGroups[uGroup];
            if (BoxesOverlap(group.bounds, box, MARGIN) &&
                std::ranges::any_of(group.vecParts,
                                    [&](std::size_t uOther) { return BoxesOverlap(boxes[uOther], box, MARGIN); }))
            {
                uFirst = uGroup;
                break;
            }
        }
        const auto itGroup =
            std::ranges::find_if(vecGroups.begin() + static_cast<std::ptrdiff_t>(uFirst), vecGroups.end(),
                                 [&](const SGroup& group) { return group.uLook == looks[uPart]; });
        if (itGroup == vecGroups.end())
        {
            vecGroups.push_back({.uLook = looks[uPart], .bounds = box, .vecParts = {uPart}});
            continue;
        }
        itGroup->bounds = GrowBox(GrowBox(itGroup->bounds, box.minimum), box.maximum);
        itGroup->vecParts.push_back(uPart);
    }
    std::vector<std::vector<std::size_t>> vecResult;
    vecResult.reserve(vecGroups.size());
    for (SGroup& group : vecGroups)
    {
        vecResult.push_back(std::move(group.vecParts));
    }
    return vecResult;
}

std::optional<SBox> FindCornerBox(const std::vector<SVector3>& vecPoints, float flTolerance)
{
    constexpr std::size_t CORNERS = 8;
    if (vecPoints.size() != CORNERS)
    {
        return std::nullopt;
    }
    SBox box = {vecPoints.front(), vecPoints.front()};
    for (const SVector3& point : vecPoints)
    {
        box = GrowBox(box, point);
    }
    // Every corner of the box has to be one of the points.
    const std::array<SVector3, CORNERS> corners = BoxCorners(box);
    for (const SVector3& corner : corners)
    {
        const bool bFound = std::any_of(vecPoints.begin(), vecPoints.end(),
                                        [&](const SVector3& point) { return Length(point - corner) <= flTolerance; });
        if (!bFound)
        {
            return std::nullopt;
        }
    }
    return box;
}

void AppendBoxEdges(const SBox& box, const SMatrix4& transform, std::vector<SVector3>& vecLines)
{
    std::array<SVector3, 8> corners = BoxCorners(box);
    for (SVector3& corner : corners)
    {
        corner = TransformPoint(transform, corner);
    }
    // Corner i has bit 0 for the maximum in X, bit 1 in Y, bit 2 in Z; an edge
    // joins two corners that differ in one bit.
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        for (const std::size_t uBit : {1U, 2U, 4U})
        {
            if ((i & uBit) == 0)
            {
                vecLines.push_back(corners[i]);
                vecLines.push_back(corners[i | uBit]);
            }
        }
    }
}

void AppendCrosses(const std::vector<SVector3>& vecPoints, float flSize, const SMatrix4& transform,
                   std::vector<SVector3>& vecLines)
{
    const float flHalf = flSize * 0.5F;
    const std::array<SVector3, 3> axes = {SVector3{flHalf, 0.0F, 0.0F}, SVector3{0.0F, flHalf, 0.0F},
                                          SVector3{0.0F, 0.0F, flHalf}};
    for (const SVector3& point : vecPoints)
    {
        for (const SVector3& axis : axes)
        {
            vecLines.push_back(TransformPoint(transform, point - axis));
            vecLines.push_back(TransformPoint(transform, point + axis));
        }
    }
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
