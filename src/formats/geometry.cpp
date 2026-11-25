/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    geometry.cpp
 * Purpose: Parsing and validation of polygon models.
 * Source:  Format derived from our own analysis, see docs/formats/geometry.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/geometry.hpp"

#include "formats/binary_read.hpp"

namespace amber::formats
{

namespace
{

constexpr std::size_t HEADER_SIZE = 44;
constexpr std::size_t POINT_SIZE = 12;
constexpr std::size_t VERTEX_SIZE = 32;
constexpr std::size_t INDEX_SIZE = 4;
constexpr std::size_t FACE_SIZE = 40;
constexpr std::uint32_t MIN_CORNERS = 3;

SVector3 ReadVector3(std::span<const std::uint8_t> data, std::size_t uOffset)
{
    return {ReadF32(data, uOffset), ReadF32(data, uOffset + 4), ReadF32(data, uOffset + 8)};
}

} // namespace

std::optional<SGeometry> ParseGeometry(std::span<const std::uint8_t> data, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (data.size() < HEADER_SIZE)
    {
        return Fail("geometry block is too small");
    }

    const std::uint32_t uPointCount = ReadU32(data, 24);
    const std::uint32_t uVertexCount = ReadU32(data, 28);
    const std::uint32_t uIndexCount = ReadU32(data, 32);
    const std::uint32_t uExtraCount = ReadU32(data, 36);
    const std::uint32_t uFaceCount = ReadU32(data, 40);

    // 64 bit, so that counts from a damaged file cannot overflow. A matching
    // size also guarantees that every section lies inside the data.
    const std::uint64_t uExpected = HEADER_SIZE + std::uint64_t{uPointCount} * POINT_SIZE +
                                    std::uint64_t{uVertexCount} * VERTEX_SIZE +
                                    std::uint64_t{uIndexCount} * INDEX_SIZE + std::uint64_t{uExtraCount} * POINT_SIZE +
                                    std::uint64_t{uFaceCount} * FACE_SIZE;
    if (uExpected != data.size())
    {
        return Fail("not a polygon model");
    }

    SGeometry geometry;
    geometry.uMaterialId = ReadU32(data, 0);
    for (std::size_t i = 0; i < geometry.uUnknownHeader.size(); ++i)
    {
        geometry.uUnknownHeader[i] = ReadU32(data, 4 + i * 4);
    }

    std::size_t uPos = HEADER_SIZE;
    geometry.vecPoints.reserve(uPointCount);
    for (std::uint32_t i = 0; i < uPointCount; ++i, uPos += POINT_SIZE)
    {
        geometry.vecPoints.push_back(ReadVector3(data, uPos));
    }

    geometry.vecVertices.reserve(uVertexCount);
    for (std::uint32_t i = 0; i < uVertexCount; ++i, uPos += VERTEX_SIZE)
    {
        const SGeometryVertex vertex = {ReadU32(data, uPos),
                                        ReadVector3(data, uPos + 4),
                                        {ReadF32(data, uPos + 16), ReadF32(data, uPos + 20)},
                                        {ReadU32(data, uPos + 24), ReadU32(data, uPos + 28)}};
        if (vertex.uPoint >= uPointCount)
        {
            return Fail("vertex refers to a missing point");
        }
        geometry.vecVertices.push_back(vertex);
    }

    geometry.vecIndices.reserve(uIndexCount);
    for (std::uint32_t i = 0; i < uIndexCount; ++i, uPos += INDEX_SIZE)
    {
        const std::uint32_t uIndex = ReadU32(data, uPos);
        if (uIndex >= uVertexCount)
        {
            return Fail("index refers to a missing vertex");
        }
        geometry.vecIndices.push_back(uIndex);
    }

    // The faces come before the extra points, unlike their counts in the header.
    geometry.vecFaces.reserve(uFaceCount);
    for (std::uint32_t i = 0; i < uFaceCount; ++i, uPos += FACE_SIZE)
    {
        const SGeometryFace face = {ReadU32(data, uPos), ReadU32(data, uPos + 4), ReadVector3(data, uPos + 8),
                                    ReadF32(data, uPos + 20), ReadU32(data, uPos + 24)};
        if (face.uCornerCount < MIN_CORNERS || face.uFirstIndex > uIndexCount ||
            face.uCornerCount > uIndexCount - face.uFirstIndex)
        {
            return Fail("face refers to missing indices");
        }
        geometry.vecFaces.push_back(face);
    }

    geometry.vecExtraPoints.reserve(uExtraCount);
    for (std::uint32_t i = 0; i < uExtraCount; ++i, uPos += POINT_SIZE)
    {
        geometry.vecExtraPoints.push_back(ReadVector3(data, uPos));
    }

    return geometry;
}

} // namespace amber::formats
