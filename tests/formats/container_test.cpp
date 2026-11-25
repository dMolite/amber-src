/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    container_test.cpp
 * Purpose: Tests of the level container parser with synthetic containers.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <string>

using amber::formats::CContainer;
using amber::tests::AppendText;
using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t FIRST_ENTRY = 48;
constexpr std::size_t DATA_START = FIRST_ENTRY + 2 * 32;
constexpr std::size_t NAME_TABLE = DATA_START + 5;

// Two entries sharing key 7 ("abc" and "de") and two names, one without data.
std::vector<std::uint8_t> MakeContainer()
{
    std::vector<std::uint8_t> vecData;
    AppendU32(vecData, 0x0ACEBABE);
    AppendU32(vecData, 0); // file size, set below
    AppendU32(vecData, 2); // entries
    AppendU32(vecData, 2); // names
    AppendU32(vecData, 0); // name table size, set below
    AppendU32(vecData, NAME_TABLE);
    vecData.resize(FIRST_ENTRY);

    const std::uint32_t uSizes[] = {3, 2};
    std::uint32_t uOffset = DATA_START;
    std::uint32_t uId = 0x80000000;
    for (const std::uint32_t uSize : uSizes)
    {
        // key, 0, offset, size, 0, 0, type, ID
        for (const std::uint32_t uValue : {7U, 0U, uOffset, uSize, 0U, 0U, 8U, uId})
        {
            AppendU32(vecData, uValue);
        }
        uOffset += uSize;
        ++uId;
    }
    AppendText(vecData, "abcde");

    for (const std::uint32_t uValue : {7U, 5U, 1U})
    {
        AppendU32(vecData, uValue);
    }
    AppendText(vecData, std::string_view("Rock\0", 5));
    for (const std::uint32_t uValue : {9U, 1U, 2U})
    {
        AppendU32(vecData, uValue);
    }
    AppendText(vecData, std::string_view("\0", 1));

    SetU32(vecData, 4, static_cast<std::uint32_t>(vecData.size()));
    SetU32(vecData, 16, static_cast<std::uint32_t>(vecData.size() - NAME_TABLE));
    return vecData;
}

std::string ErrorOf(std::vector<std::uint8_t> vecData)
{
    std::string strError;
    return CContainer::Parse(std::move(vecData), strError) ? "" : strError;
}

std::string ErrorWith(std::size_t uOffset, std::uint32_t uValue)
{
    auto vecData = MakeContainer();
    SetU32(vecData, uOffset, uValue);
    return ErrorOf(std::move(vecData));
}

} // namespace

TEST_CASE("container delivers entries, data and names")
{
    std::string strError;
    const auto container = CContainer::Parse(MakeContainer(), strError);
    REQUIRE(container.has_value());
    REQUIRE(container->GetEntries().size() == 2);
    REQUIRE(container->GetNames().size() == 2);

    const auto& first = container->GetEntries()[0];
    CHECK(first.uKey == 7);
    CHECK(first.uType == static_cast<std::uint32_t>(amber::formats::EBlockType::GEOMETRY));
    CHECK(first.uId == 0x80000000);
    CHECK(container->FindById(0x80000001) == &container->GetEntries()[1]);
    CHECK(container->FindById(0x80000002) == nullptr);
    const auto data = container->GetData(container->GetEntries()[1]);
    CHECK(std::string(data.begin(), data.end()) == "de");

    REQUIRE(container->FindName(7) != nullptr);
    CHECK(*container->FindName(7) == "Rock");
    REQUIRE(container->FindName(9) != nullptr);
    CHECK(container->FindName(9)->empty());
    CHECK(container->FindName(8) == nullptr);
}

TEST_CASE("container rejects a damaged header")
{
    CHECK(ErrorOf({}) == "not a level container");
    CHECK(ErrorWith(0, 0x12345678) == "not a level container");
    CHECK(ErrorWith(4, 1) == "stored size differs from the data size");
    CHECK(ErrorWith(8, 0xFFFFFFFF) == "directory is larger than the file");
    CHECK(ErrorWith(16, 1) == "name table does not fit the file");
    CHECK(ErrorWith(20, 0xFFFFFFFF) == "name table does not fit the file");
    CHECK(ErrorWith(20, 4) == "name table does not fit the file");
}

TEST_CASE("container rejects entries outside the data area")
{
    CHECK(ErrorWith(FIRST_ENTRY + 8, 0) == "entry points outside the data area");
    CHECK(ErrorWith(FIRST_ENTRY + 8, 0xFFFFFFFF) == "entry points outside the data area");
    CHECK(ErrorWith(FIRST_ENTRY + 12, 6) == "entry points outside the data area");
    CHECK(ErrorWith(FIRST_ENTRY + 12, 0xFFFFFFFF) == "entry points outside the data area");
}

TEST_CASE("container rejects a damaged name table")
{
    CHECK(ErrorWith(12, 3) == "name table ends too early");
    CHECK(ErrorWith(12, 1) == "unexpected data after the name table");
    CHECK(ErrorWith(NAME_TABLE + 4, 0) == "damaged name record");
    CHECK(ErrorWith(NAME_TABLE + 4, 4) == "damaged name record");
    CHECK(ErrorWith(NAME_TABLE + 4, 0xFFFFFFFF) == "damaged name record");
}
