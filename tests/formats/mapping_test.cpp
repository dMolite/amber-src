/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mapping_test.cpp
 * Purpose: Tests of the mapping parser with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/mapping.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <string>

using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t INDICES = 12 + 2 * 8;

// One triangle with two texture coordinates.
std::vector<std::uint8_t> MakeMapping()
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : {0x80000007U, 2U, 1U})
    {
        AppendU32(vecData, uValue);
    }
    for (const float flValue : {0.25F, 0.5F, 0.75F, 1.0F})
    {
        AppendU32(vecData, std::bit_cast<std::uint32_t>(flValue));
    }
    // three indices and the material slot
    for (const std::uint32_t uValue : {0U, 1U, 0U, 4U})
    {
        AppendU32(vecData, uValue);
    }
    return vecData;
}

std::string ErrorOf(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    return amber::formats::ParseMapping(vecData, strError) ? "" : strError;
}

std::string ErrorWith(std::size_t uOffset, std::uint32_t uValue)
{
    auto vecData = MakeMapping();
    SetU32(vecData, uOffset, uValue);
    return ErrorOf(vecData);
}

} // namespace

TEST_CASE("short mapping names only the material")
{
    std::vector<std::uint8_t> vecData;
    AppendU32(vecData, 0x80000003);
    std::string strError;
    const auto mapping = amber::formats::ParseMapping(vecData, strError);
    REQUIRE(mapping.has_value());
    CHECK(mapping->uMaterialId == 0x80000003);
    CHECK(mapping->vecIndices.empty());
}

TEST_CASE("mapping delivers texture coordinates, indices and slots")
{
    std::string strError;
    const auto mapping = amber::formats::ParseMapping(MakeMapping(), strError);
    REQUIRE(mapping.has_value());
    CHECK(mapping->uMaterialId == 0x80000007);
    REQUIRE(mapping->vecTextureCoordinates.size() == 2);
    CHECK(mapping->vecTextureCoordinates[1].flX == 0.75F);
    REQUIRE(mapping->vecIndices.size() == 3);
    CHECK(mapping->vecIndices[1] == 1);
    REQUIRE(mapping->vecMaterialSlots.size() == 1);
    CHECK(mapping->vecMaterialSlots[0] == 4);
}

TEST_CASE("mapping without coordinates may only hold zero indices")
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : {1U, 0U, 1U, 0U, 0U, 0U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    CHECK(ErrorOf(vecData).empty());
    SetU32(vecData, 12, 1);
    CHECK(ErrorOf(vecData) == "mapping refers to a missing texture coordinate");
}

TEST_CASE("mapping rejects damaged data")
{
    CHECK(ErrorOf({}) == "mapping block is too small");
    CHECK(ErrorOf(std::vector<std::uint8_t>(8)) == "mapping block is too small");
    CHECK(ErrorWith(4, 0xFFFFFFFF) == "mapping size does not match its counts");
    CHECK(ErrorWith(8, 0xFFFFFFFF) == "mapping size does not match its counts");
    CHECK(ErrorWith(INDICES, 2) == "mapping refers to a missing texture coordinate");
}
