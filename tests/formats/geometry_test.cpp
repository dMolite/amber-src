/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    geometry_test.cpp
 * Purpose: Tests of the polygon model parser with a synthetic square.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/geometry.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <string>

using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t HEADER_SIZE = 44;
constexpr std::size_t VERTICES = HEADER_SIZE + 4 * 12;
constexpr std::size_t INDICES = VERTICES + 4 * 32;
constexpr std::size_t FACES = INDICES + 5 * 4;

void AppendF32(std::vector<std::uint8_t>& vecData, float flValue)
{
    AppendU32(vecData, std::bit_cast<std::uint32_t>(flValue));
}

// One square in the plane z = 2: 4 points, 4 vertices, 5 indices (one unused),
// 1 face and 1 extra point.
std::vector<std::uint8_t> MakeSquare()
{
    std::vector<std::uint8_t> vecData;
    // material, five unknown words, then the counts P, V, I, extra, F
    for (const std::uint32_t uValue : {0x80000005U, 1U, 2U, 3U, 4U, 5U, 4U, 4U, 5U, 1U, 1U})
    {
        AppendU32(vecData, uValue);
    }
    const float flCorners[4][2] = {{0.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}};
    for (const auto& flCorner : flCorners)
    {
        AppendF32(vecData, flCorner[0]);
        AppendF32(vecData, flCorner[1]);
        AppendF32(vecData, 2.0F);
    }
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        AppendU32(vecData, i);
        for (const float flValue : {0.0F, 0.0F, 1.0F, flCorners[i][0], flCorners[i][1]})
        {
            AppendF32(vecData, flValue);
        }
        AppendU32(vecData, 1);
        AppendU32(vecData, 0);
    }
    for (const std::uint32_t uIndex : {0U, 1U, 2U, 3U, 0U})
    {
        AppendU32(vecData, uIndex);
    }
    AppendU32(vecData, 4);
    AppendU32(vecData, 0);
    for (const float flValue : {0.0F, 0.0F, 1.0F, -2.0F})
    {
        AppendF32(vecData, flValue);
    }
    // material slot and three unknown words
    for (const std::uint32_t uValue : {3U, 0U, 0U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    for (const float flValue : {7.0F, 8.0F, 9.0F})
    {
        AppendF32(vecData, flValue);
    }
    return vecData;
}

std::string ErrorWith(std::size_t uOffset, std::uint32_t uValue)
{
    auto vecData = MakeSquare();
    SetU32(vecData, uOffset, uValue);
    std::string strError;
    return amber::formats::ParseGeometry(vecData, strError) ? "" : strError;
}

} // namespace

TEST_CASE("geometry delivers all sections")
{
    std::string strError;
    const auto geometry = amber::formats::ParseGeometry(MakeSquare(), strError);
    REQUIRE(geometry.has_value());

    CHECK(geometry->uMaterialId == 0x80000005);
    CHECK(geometry->uUnknownHeader[4] == 5);
    REQUIRE(geometry->vecPoints.size() == 4);
    REQUIRE(geometry->vecVertices.size() == 4);
    REQUIRE(geometry->vecIndices.size() == 5);
    REQUIRE(geometry->vecFaces.size() == 1);
    REQUIRE(geometry->vecExtraPoints.size() == 1);

    CHECK(geometry->vecPoints[2].flX == 1.0F);
    CHECK(geometry->vecPoints[2].flZ == 2.0F);
    CHECK(geometry->vecVertices[3].uPoint == 3);
    CHECK(geometry->vecVertices[3].normal.flZ == 1.0F);
    CHECK(geometry->vecVertices[3].textureCoordinate.flY == 1.0F);
    CHECK(geometry->vecVertices[3].uUnknown24[0] == 1);
    CHECK(geometry->vecFaces[0].uCornerCount == 4);
    CHECK(geometry->vecFaces[0].flPlaneDistance == -2.0F);
    CHECK(geometry->vecFaces[0].uMaterialSlot == 3);
    CHECK(geometry->vecExtraPoints[0].flZ == 9.0F);
}

TEST_CASE("geometry rejects blocks whose size does not match the counts")
{
    std::string strError;
    CHECK_FALSE(amber::formats::ParseGeometry(std::vector<std::uint8_t>(43), strError));
    CHECK(strError == "geometry block is too small");

    for (const std::size_t uCountOffset : {24U, 28U, 32U, 36U, 40U})
    {
        CHECK(ErrorWith(uCountOffset, 100) == "not a polygon model");
        CHECK(ErrorWith(uCountOffset, 0xFFFFFFFF) == "not a polygon model");
    }
}

TEST_CASE("geometry rejects references outside their section")
{
    CHECK(ErrorWith(VERTICES, 4) == "vertex refers to a missing point");
    CHECK(ErrorWith(INDICES + 16, 4) == "index refers to a missing vertex");
    CHECK(ErrorWith(FACES, 2) == "face refers to missing indices");
    CHECK(ErrorWith(FACES, 6) == "face refers to missing indices");
    CHECK(ErrorWith(FACES + 4, 2) == "face refers to missing indices");
    CHECK(ErrorWith(FACES + 4, 0xFFFFFFFF) == "face refers to missing indices");
}
