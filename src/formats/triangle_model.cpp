/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    triangle_model.cpp
 * Purpose: Parsing and validation of triangle models.
 * Source:  Format derived from our own analysis, see docs/formats/geometry.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/triangle_model.hpp"

#include "formats/binary_read.hpp"

namespace amber::formats
{

namespace
{

constexpr std::size_t HEADER_SIZE = 40;
constexpr std::size_t VECTOR_SIZE = 12;
constexpr std::size_t INDEX_SIZE = 4;

// Reads uCount vectors and moves uPos behind them.
std::vector<SVector3> ReadVectors(std::span<const std::uint8_t> data, std::size_t& uPos, std::size_t uCount)
{
    std::vector<SVector3> vecResult;
    vecResult.reserve(uCount);
    for (std::size_t i = 0; i < uCount; ++i, uPos += VECTOR_SIZE)
    {
        vecResult.push_back({ReadF32(data, uPos), ReadF32(data, uPos + 4), ReadF32(data, uPos + 8)});
    }
    return vecResult;
}

} // namespace

std::optional<STriangleModel> ParseTriangleModel(std::span<const std::uint8_t> data, std::string& strError)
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

    const std::uint32_t uPointCount = ReadU32(data, 12);
    const std::uint32_t uTriangleCount = ReadU32(data, 16);
    const std::uint32_t uIndexCount = ReadU32(data, 20);
    const std::uint32_t uExtraCount = ReadU32(data, 24);

    // 64 bit, so that counts from a damaged file cannot overflow. Every index
    // comes with a normal of its own.
    const std::uint64_t uExpected = HEADER_SIZE + std::uint64_t{uPointCount} * VECTOR_SIZE +
                                    std::uint64_t{uIndexCount} * (INDEX_SIZE + VECTOR_SIZE) +
                                    std::uint64_t{uTriangleCount} * VECTOR_SIZE +
                                    std::uint64_t{uExtraCount} * VECTOR_SIZE;
    if (uExpected != data.size() || uIndexCount != std::uint64_t{uTriangleCount} * 3)
    {
        return Fail("not a triangle model");
    }

    STriangleModel model;
    model.uUnknownHeader = {ReadU32(data, 0),  ReadU32(data, 4),  ReadU32(data, 8),
                            ReadU32(data, 28), ReadU32(data, 32), ReadU32(data, 36)};

    std::size_t uPos = HEADER_SIZE;
    model.vecPoints = ReadVectors(data, uPos, uPointCount);

    model.vecIndices.reserve(uIndexCount);
    for (std::uint32_t i = 0; i < uIndexCount; ++i, uPos += INDEX_SIZE)
    {
        const std::uint32_t uIndex = ReadU32(data, uPos);
        if (uIndex >= uPointCount)
        {
            return Fail("index refers to a missing point");
        }
        model.vecIndices.push_back(uIndex);
    }

    model.vecFaceNormals = ReadVectors(data, uPos, uTriangleCount);
    model.vecCornerNormals = ReadVectors(data, uPos, uIndexCount);
    model.vecExtraPoints = ReadVectors(data, uPos, uExtraCount);
    return model;
}

} // namespace amber::formats
