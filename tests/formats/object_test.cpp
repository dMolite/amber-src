/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    object_test.cpp
 * Purpose: Tests of the object block parser with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/object.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using amber::tests::AppendU32;

TEST_CASE("object block delivers key, geometry and mapping")
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : {7U, 20U, 30U, 0U, 0U, 0U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    std::string strError;
    const auto object = amber::formats::ParseObject(vecData, strError);
    REQUIRE(object.has_value());
    CHECK(object->uKey == 7);
    CHECK(object->uGeometryId == 20);
    CHECK(object->uMappingId == 30);
}

TEST_CASE("object block of the wrong size is refused")
{
    const std::vector<std::uint8_t> vecData(24);
    std::string strError;
    CHECK_FALSE(amber::formats::ParseObject(vecData, strError).has_value());
    CHECK(strError == "object block has 24 bytes instead of 28");
}
