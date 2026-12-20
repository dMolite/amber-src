/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    material_test.cpp
 * Purpose: Tests of the material parser with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/material.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <string>

using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

// Two slots with the keys 10..15, stored list by list, and the color values
// 100..105, stored as one red, green, blue group per slot, followed by five
// zeros.
std::vector<std::uint8_t> MakeMaterial()
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : {2U, 10U, 11U, 12U, 13U, 14U, 15U, 100U, 101U, 102U, 103U, 104U, 105U})
    {
        AppendU32(vecData, uValue);
    }
    vecData.resize(vecData.size() + 20);
    return vecData;
}

std::string ErrorOf(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    return amber::formats::ParseMaterial(vecData, strError) ? "" : strError;
}

} // namespace

TEST_CASE("material assigns the texture lists and color groups to the slots")
{
    std::string strError;
    const auto material = amber::formats::ParseMaterial(MakeMaterial(), strError);
    REQUIRE(material.has_value());
    REQUIRE(material->vecSlots.size() == 2);

    CHECK(material->vecSlots[0].uTextureKeys[0] == 10);
    CHECK(material->vecSlots[1].uTextureKeys[0] == 11);
    CHECK(material->vecSlots[0].uTextureKeys[1] == 12);
    CHECK(material->vecSlots[1].uTextureKeys[2] == 15);
    CHECK(material->vecSlots[0].uColor[0] == 100);
    CHECK(material->vecSlots[0].uColor[1] == 101);
    CHECK(material->vecSlots[0].uColor[2] == 102);
    CHECK(material->vecSlots[1].uColor[0] == 103);
    CHECK(material->vecSlots[1].uColor[2] == 105);
}

TEST_CASE("material may have no slots")
{
    std::string strError;
    const auto material = amber::formats::ParseMaterial(std::vector<std::uint8_t>(24), strError);
    REQUIRE(material.has_value());
    CHECK(material->vecSlots.empty());
}

TEST_CASE("material rejects a size that does not match the slot count")
{
    const std::string strExpected = "material size does not match the slot count";
    CHECK(ErrorOf({}) == strExpected);
    CHECK(ErrorOf(std::vector<std::uint8_t>(23)) == strExpected);

    for (const std::uint32_t uCount : {0U, 1U, 3U, 0xFFFFFFFFU})
    {
        auto vecData = MakeMaterial();
        SetU32(vecData, 0, uCount);
        CHECK(ErrorOf(vecData) == strExpected);
    }

    auto vecData = MakeMaterial();
    vecData.push_back(0);
    CHECK(ErrorOf(vecData) == strExpected);
}
