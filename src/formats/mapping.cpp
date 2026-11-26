/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mapping.cpp
 * Purpose: Parsing and validation of mapping blocks.
 * Source:  Format derived from our own analysis, see docs/formats/mapping.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/mapping.hpp"

#include "formats/binary_read.hpp"

namespace amber::formats
{

namespace
{

// The short form consists of the material only.
constexpr std::size_t SHORT_SIZE = 4;
constexpr std::size_t HEADER_SIZE = 12;
constexpr std::size_t COORDINATE_SIZE = 8;
// Three indices and the material slot.
constexpr std::size_t TRIANGLE_SIZE = 16;

} // namespace

std::optional<SMapping> ParseMapping(std::span<const std::uint8_t> data, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    SMapping mapping;
    if (data.size() == SHORT_SIZE)
    {
        mapping.uMaterialId = ReadU32(data, 0);
        return mapping;
    }
    if (data.size() < HEADER_SIZE)
    {
        return Fail("mapping block is too small");
    }

    mapping.uMaterialId = ReadU32(data, 0);
    const std::uint32_t uCoordinateCount = ReadU32(data, 4);
    const std::uint32_t uTriangleCount = ReadU32(data, 8);
    const std::uint64_t uExpected =
        HEADER_SIZE + std::uint64_t{uCoordinateCount} * COORDINATE_SIZE + std::uint64_t{uTriangleCount} * TRIANGLE_SIZE;
    if (uExpected != data.size())
    {
        return Fail("mapping size does not match its counts");
    }

    std::size_t uPos = HEADER_SIZE;
    mapping.vecTextureCoordinates.reserve(uCoordinateCount);
    for (std::uint32_t i = 0; i < uCoordinateCount; ++i, uPos += COORDINATE_SIZE)
    {
        mapping.vecTextureCoordinates.push_back({ReadF32(data, uPos), ReadF32(data, uPos + 4)});
    }

    // The size check above limits the triangle count, so this cannot overflow.
    const std::size_t uIndexCount = std::size_t{uTriangleCount} * 3;
    mapping.vecIndices.reserve(uIndexCount);
    for (std::size_t i = 0; i < uIndexCount; ++i, uPos += 4)
    {
        const std::uint32_t uIndex = ReadU32(data, uPos);
        // Without coordinates the file stores zeros.
        if (uIndex >= uCoordinateCount && (uCoordinateCount != 0 || uIndex != 0))
        {
            return Fail("mapping refers to a missing texture coordinate");
        }
        mapping.vecIndices.push_back(uIndex);
    }

    mapping.vecMaterialSlots.reserve(uTriangleCount);
    for (std::uint32_t i = 0; i < uTriangleCount; ++i, uPos += 4)
    {
        mapping.vecMaterialSlots.push_back(ReadU32(data, uPos));
    }
    return mapping;
}

} // namespace amber::formats
