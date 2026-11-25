/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    geometry.hpp
 * Purpose: Reads polygon models from geometry blocks of the level container.
 * Source:  Format derived from our own analysis, see docs/formats/geometry.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

struct SVector2
{
    float flX;
    float flY;
};

struct SVector3
{
    float flX;
    float flY;
    float flZ;
};

// A corner as used by the faces: a position with its own normal and texture
// coordinate.
struct SGeometryVertex
{
    std::uint32_t uPoint;
    SVector3 normal;
    SVector2 textureCoordinate;
    // Meaning not known yet.
    std::array<std::uint32_t, 2> uUnknown24;
};

// A flat polygon. Its corners are the vertices named by the indices
// uFirstIndex to uFirstIndex + uCornerCount - 1.
struct SGeometryFace
{
    std::uint32_t uCornerCount;
    std::uint32_t uFirstIndex;
    // Plane of the face: normal * point + flPlaneDistance = 0.
    SVector3 normal;
    float flPlaneDistance;
    // Slot of the material the face uses. Our interpretation: the value always
    // fits the material, but this is not confirmed by drawing textures yet.
    std::uint32_t uMaterialSlot;
};

struct SGeometry
{
    // Block ID of the material, 0 if there is none.
    std::uint32_t uMaterialId = 0;
    // Header words 1 to 5, meaning not known yet.
    std::array<std::uint32_t, 5> uUnknownHeader{};

    std::vector<SVector3> vecPoints;
    std::vector<SGeometryVertex> vecVertices;
    // Positions in vecVertices. Not every index belongs to a face.
    std::vector<std::uint32_t> vecIndices;
    std::vector<SGeometryFace> vecFaces;
    // A second list of positions, purpose not known yet.
    std::vector<SVector3> vecExtraPoints;
};

// Parses a polygon model. All references in the result are validated. Returns
// nothing and a reason in strError for damaged data and for the other kind of
// geometry block, which is not understood yet.
std::optional<SGeometry> ParseGeometry(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
