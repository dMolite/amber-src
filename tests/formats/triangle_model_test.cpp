/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    triangle_model_test.cpp
 * Purpose: Tests of the triangle model parser and its mesh with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/triangle_model.hpp"
#include "render/mesh_data.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <string>

using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t INDICES = 40 + 3 * 12;

void AppendVector(std::vector<std::uint8_t>& vecData, float flX, float flY, float flZ)
{
    for (const float flValue : {flX, flY, flZ})
    {
        AppendU32(vecData, std::bit_cast<std::uint32_t>(flValue));
    }
}

// One triangle: 3 points, 3 indices and 1 extra point. The second corner has no
// normal of its own.
std::vector<std::uint8_t> MakeTriangle()
{
    std::vector<std::uint8_t> vecData;
    // three unknown words, then P, F, I, E and three unknown words
    for (const std::uint32_t uValue : {1U, 2U, 3U, 3U, 1U, 3U, 1U, 128U, 128U, 129U})
    {
        AppendU32(vecData, uValue);
    }
    AppendVector(vecData, 0.0F, 0.0F, 0.0F);
    AppendVector(vecData, 1.0F, 0.0F, 0.0F);
    AppendVector(vecData, 0.0F, 1.0F, 0.0F);
    for (const std::uint32_t uIndex : {0U, 1U, 2U})
    {
        AppendU32(vecData, uIndex);
    }
    AppendVector(vecData, 0.0F, 0.0F, 1.0F);
    AppendVector(vecData, 1.0F, 0.0F, 0.0F);
    AppendVector(vecData, 0.0F, 0.0F, 0.0F);
    AppendVector(vecData, 0.0F, 1.0F, 0.0F);
    AppendVector(vecData, 7.0F, 8.0F, 9.0F);
    return vecData;
}

std::string ErrorWith(std::size_t uOffset, std::uint32_t uValue)
{
    auto vecData = MakeTriangle();
    SetU32(vecData, uOffset, uValue);
    std::string strError;
    return amber::formats::ParseTriangleModel(vecData, strError) ? "" : strError;
}

} // namespace

TEST_CASE("triangle model delivers all sections")
{
    std::string strError;
    const auto model = amber::formats::ParseTriangleModel(MakeTriangle(), strError);
    REQUIRE(model.has_value());
    CHECK(model->uUnknownHeader[0] == 1);
    CHECK(model->uUnknownHeader[5] == 129);
    REQUIRE(model->vecPoints.size() == 3);
    REQUIRE(model->vecIndices.size() == 3);
    REQUIRE(model->vecFaceNormals.size() == 1);
    REQUIRE(model->vecCornerNormals.size() == 3);
    REQUIRE(model->vecExtraPoints.size() == 1);
    CHECK(model->vecPoints[2].flY == 1.0F);
    CHECK(model->vecFaceNormals[0].flZ == 1.0F);
    CHECK(model->vecExtraPoints[0].flZ == 9.0F);

    const auto vecMesh = amber::BuildMesh(*model, nullptr).vecVertices;
    REQUIRE(vecMesh.size() == 3);
    CHECK(vecMesh[0].normal.flX == 1.0F);
    // The missing corner normal is replaced by the face normal.
    CHECK(vecMesh[1].normal.flZ == 1.0F);
    CHECK(vecMesh[2].normal.flY == 1.0F);
    CHECK(vecMesh[2].position.flY == 1.0F);
}

TEST_CASE("triangle model rejects damaged data")
{
    std::string strError;
    CHECK_FALSE(amber::formats::ParseTriangleModel(std::vector<std::uint8_t>(39), strError));
    CHECK(strError == "geometry block is too small");

    for (const std::size_t uCountOffset : {12U, 16U, 20U, 24U})
    {
        CHECK(ErrorWith(uCountOffset, 100) == "not a triangle model");
        CHECK(ErrorWith(uCountOffset, 0xFFFFFFFF) == "not a triangle model");
    }
    CHECK(ErrorWith(INDICES + 4, 3) == "index refers to a missing point");
}
