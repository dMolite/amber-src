/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    region_test.cpp
 * Purpose: Tests of the region parser with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/region.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <string>

using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t SECOND_RECORD = 4 + 44;

void AppendF32(std::vector<std::uint8_t>& vecData, float flValue)
{
    AppendU32(vecData, std::bit_cast<std::uint32_t>(flValue));
}

// Two placements of one object, only the first with a property set.
std::vector<std::uint8_t> MakeRegion()
{
    std::vector<std::uint8_t> vecData;
    AppendU32(vecData, 2);
    for (const std::uint32_t uPropertySet : {7U, 0U})
    {
        AppendU32(vecData, 0x80000005);
        AppendU32(vecData, 0x100 + uPropertySet);
        for (const float flValue : {1.0F, 2.0F, 3.0F, 0.25F, -0.5F, 1.5F, 2.5F})
        {
            AppendF32(vecData, flValue);
        }
        AppendU32(vecData, uPropertySet);
        AppendU32(vecData, uPropertySet != 0 ? 1 : 0);
    }
    AppendU32(vecData, 0x80000009);
    return vecData;
}

std::string ErrorOf(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    return amber::formats::ParseRegion(vecData, strError) ? "" : strError;
}

std::string ErrorWith(std::size_t uOffset, std::uint32_t uValue)
{
    auto vecData = MakeRegion();
    SetU32(vecData, uOffset, uValue);
    return ErrorOf(vecData);
}

} // namespace

TEST_CASE("region delivers placements and the value table")
{
    std::string strError;
    const auto region = amber::formats::ParseRegion(MakeRegion(), strError);
    REQUIRE(region.has_value());
    CHECK(region->uValueTableId == 0x80000009);
    REQUIRE(region->vecPlacements.size() == 2);

    const amber::formats::SPlacement& placement = region->vecPlacements[0];
    CHECK(placement.uObjectId == 0x80000005);
    CHECK(placement.uNameKey == 0x107);
    CHECK(placement.position.flX == 1.0F);
    CHECK(placement.position.flZ == 3.0F);
    CHECK(placement.rotation.flX == 0.25F);
    CHECK(placement.rotation.flZ == 1.5F);
    CHECK(placement.flScale == 2.5F);
    CHECK(placement.uPropertySet == 7);
    CHECK(region->vecPlacements[1].uPropertySet == 0);
}

TEST_CASE("region may be empty")
{
    std::vector<std::uint8_t> vecData;
    AppendU32(vecData, 0);
    AppendU32(vecData, 0x80000001);
    std::string strError;
    const auto region = amber::formats::ParseRegion(vecData, strError);
    REQUIRE(region.has_value());
    CHECK(region->vecPlacements.empty());
    CHECK(region->uValueTableId == 0x80000001);
}

TEST_CASE("region rejects damaged data")
{
    CHECK(ErrorOf({}) == "region block is too small");
    CHECK(ErrorOf(std::vector<std::uint8_t>(4)) == "region block is too small");
    CHECK(ErrorWith(0, 3) == "region size does not match its count");
    CHECK(ErrorWith(0, 0xFFFFFFFF) == "region size does not match its count");

    const std::uint32_t uNan = 0x7FC00000;
    CHECK(ErrorWith(SECOND_RECORD + 8, uNan) == "placement has an invalid position or rotation");
    CHECK(ErrorWith(SECOND_RECORD + 28, uNan) == "placement has an invalid position or rotation");
    CHECK(ErrorWith(SECOND_RECORD + 32, uNan) == "placement has an invalid scale");
    CHECK(ErrorWith(SECOND_RECORD + 32, 0) == "placement has an invalid scale");
    CHECK(ErrorWith(SECOND_RECORD + 36, 1) == "placement contradicts itself about its property set");
    CHECK(ErrorWith(SECOND_RECORD + 40, 1) == "placement contradicts itself about its property set");
}
