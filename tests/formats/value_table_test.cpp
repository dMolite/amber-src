/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    value_table_test.cpp
 * Purpose: Tests of the value table parser with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/value_table.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <string>
#include <variant>

using amber::tests::AppendText;
using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

// Offsets inside the table built below.
constexpr std::size_t FIRST_STRING_NUMBER = 20 + 5;
constexpr std::size_t VALUE_LIST = 20 + 2 * 5 + 2 * 8;
constexpr std::size_t FIRST_VALUE = VALUE_LIST + 18;

void AppendZeros(std::vector<std::uint8_t>& vecData, std::size_t uCount)
{
    vecData.insert(vecData.end(), uCount, 0);
}

void AppendValue(std::vector<std::uint8_t>& vecData, std::uint8_t uType, std::uint32_t uNumber, std::uint32_t uName,
                 const std::vector<std::uint8_t>& vecContent)
{
    vecData.insert(vecData.end(), {uType, 1, 0});
    for (const std::uint32_t uValue : {uNumber, 1U, uName, 1U})
    {
        AppendU32(vecData, uValue);
    }
    AppendZeros(vecData, 8);
    vecData.insert(vecData.end(), vecContent.begin(), vecContent.end());
    AppendU32(vecData, uNumber);
    AppendU32(vecData, 1);
}

std::vector<std::uint8_t> Numbers(std::initializer_list<std::uint32_t> values)
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : values)
    {
        AppendU32(vecData, uValue);
    }
    return vecData;
}

// Two strings, one value of every type, and a group of the first four.
std::vector<std::uint8_t> MakeTable()
{
    std::vector<std::uint8_t> vecData;
    AppendZeros(vecData, 6);
    AppendU32(vecData, 2);
    AppendZeros(vecData, 6);
    AppendU32(vecData, 2);
    for (const std::uint32_t i : {0U, 1U})
    {
        AppendText(vecData, i == 0 ? "Name" : "Text");
        vecData.push_back(0);
        AppendU32(vecData, i);
        AppendU32(vecData, 3);
    }

    AppendZeros(vecData, 5);
    AppendU32(vecData, 5);
    AppendZeros(vecData, 5);
    AppendU32(vecData, 5);
    AppendValue(vecData, 1, 0, 0, {1});
    AppendValue(vecData, 3, 1, 1, Numbers({0xFFFFFFFE}));
    AppendValue(vecData, 4, 2, 0, Numbers({std::bit_cast<std::uint32_t>(1.5F)}));
    AppendValue(vecData, 5, 3, 0, {'T', 'e', 'x', 't', 0});
    AppendValue(vecData, 6, 4, 1, Numbers({4, 0, 1, 1, 1, 2, 1, 3, 1}));
    return vecData;
}

// Start of the group value, which is the last one.
std::size_t GroupContent(const std::vector<std::uint8_t>& vecData)
{
    return vecData.size() - 8 - 36;
}

std::string ErrorOf(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    return amber::formats::ParseValueTable(vecData, strError) ? "" : strError;
}

std::string ErrorWith(std::size_t uOffset, std::uint32_t uValue)
{
    auto vecData = MakeTable();
    SetU32(vecData, uOffset, uValue);
    return ErrorOf(vecData);
}

} // namespace

TEST_CASE("value table delivers strings and values of every type")
{
    std::string strError;
    const auto table = amber::formats::ParseValueTable(MakeTable(), strError);
    REQUIRE_MESSAGE(table.has_value(), strError);
    REQUIRE(table->vecStrings.size() == 2);
    CHECK(table->vecStrings[1].strText == "Text");
    CHECK(table->vecStrings[1].uUseCount == 3);

    REQUIRE(table->vecValues.size() == 5);
    CHECK(std::get<bool>(table->vecValues[0].content));
    CHECK(std::get<std::int32_t>(table->vecValues[1].content) == -2);
    CHECK(std::get<float>(table->vecValues[2].content) == 1.5F);
    CHECK(std::get<std::string>(table->vecValues[3].content) == "Text");
    CHECK(std::get<amber::formats::ValueGroup>(table->vecValues[4].content) == amber::formats::ValueGroup{0, 1, 2, 3});
    CHECK(table->vecValues[4].uName == 1);
}

TEST_CASE("value table finds members of a group by name")
{
    std::string strError;
    const auto table = amber::formats::ParseValueTable(MakeTable(), strError);
    REQUIRE(table.has_value());
    // The first of several members with a name wins.
    CHECK(amber::formats::FindMember(*table, 4, "Name") == &table->vecValues[0]);
    CHECK(amber::formats::FindMember(*table, 4, "Text") == &table->vecValues[1]);
    CHECK(amber::formats::FindMember(*table, 4, "Other") == nullptr);
    CHECK(amber::formats::FindMember(*table, 0, "Name") == nullptr);
    CHECK(amber::formats::FindMember(*table, 5, "Name") == nullptr);
}

TEST_CASE("value table rejects damaged lists")
{
    CHECK(ErrorOf({}) == "value table has a damaged string list head");
    CHECK(ErrorWith(6, 0xFFFFFFFF) == "value table has a damaged string list head");
    CHECK(ErrorWith(16, 1) == "value table has a damaged string list head");
    CHECK(ErrorWith(FIRST_STRING_NUMBER, 1) == "value table has a damaged string");
    CHECK(ErrorWith(VALUE_LIST + 5, 0xFFFFFFFF) == "value table has a damaged value list head");

    auto vecData = MakeTable();
    vecData.push_back(0);
    CHECK(ErrorOf(vecData) == "value table has data behind its last value");
}

TEST_CASE("value table rejects damaged values")
{
    CHECK(ErrorWith(FIRST_VALUE + 3, 1) == "value table has a damaged value head");
    CHECK(ErrorWith(FIRST_VALUE + 11, 2) == "value table refers to a missing string");
    CHECK(ErrorWith(FIRST_VALUE + 19, 1) == "value table has a damaged value head");
    // the number behind the truth value
    CHECK(ErrorWith(FIRST_VALUE + 28, 1) == "value table has a damaged value end");

    auto vecData = MakeTable();
    vecData[FIRST_VALUE] = 2;
    CHECK(ErrorOf(vecData) == "value table has an unknown type");
    vecData = MakeTable();
    vecData[FIRST_VALUE + 27] = 2;
    CHECK(ErrorOf(vecData) == "value table has a damaged truth value");
}

TEST_CASE("value table rejects groups that are no tree")
{
    const std::size_t uGroup = GroupContent(MakeTable());
    // itself, and the same member twice
    CHECK(ErrorWith(uGroup + 4, 4) == "value table has an invalid group member");
    CHECK(ErrorWith(uGroup + 12, 0) == "value table has an invalid group member");
    CHECK(ErrorWith(uGroup + 8, 0) == "value table has a damaged group");
    CHECK(ErrorWith(uGroup, 0xFFFFFFFF) == "value table ends inside a value");
}

TEST_CASE("value table rejects every shortened input")
{
    const auto vecData = MakeTable();
    for (std::size_t uSize = 0; uSize < vecData.size(); ++uSize)
    {
        CHECK_FALSE(ErrorOf({vecData.begin(), vecData.begin() + static_cast<std::ptrdiff_t>(uSize)}).empty());
    }
}
