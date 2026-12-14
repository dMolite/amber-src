/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    container_test.cpp
 * Purpose: Tests of the level container parser and writer with synthetic
 *          containers.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <string>

using amber::formats::BuildContainer;
using amber::formats::CContainer;
using amber::formats::SContainerBlock;
using amber::formats::SContainerName;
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
    // The six constant header values.
    for (const std::uint32_t uValue : {0U, 12U, 10U, 0U, 0U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    REQUIRE(vecData.size() == FIRST_ENTRY);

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

TEST_CASE("container is written again byte for byte")
{
    const auto vecOriginal = MakeContainer();
    std::string strError;
    const auto container = CContainer::Parse(vecOriginal, strError);
    REQUIRE(container.has_value());

    const auto vecBlocks = container->GetBlocks();
    REQUIRE(vecBlocks.size() == 2);
    CHECK(vecBlocks[0].uId == 0x80000000);
    CHECK(vecBlocks[1].vecData == std::vector<std::uint8_t>{'d', 'e'});

    const auto built = BuildContainer(vecBlocks, container->GetNames(), strError);
    REQUIRE(built.has_value());
    CHECK(*built == vecOriginal);
}

TEST_CASE("container is built from scratch")
{
    const std::vector<SContainerBlock> vecBlocks = {{5, 0x0008, 0x80000000, {1, 2, 3}}, {6, 0x0010, 0x80000001, {}}};
    const std::vector<SContainerName> vecNames = {{5, 1, ".geometry"}, {6, 1, ""}};

    std::string strError;
    const auto built = BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE(built.has_value());

    const auto container = CContainer::Parse(*built, strError);
    REQUIRE(container.has_value());
    REQUIRE(container->GetEntries().size() == 2);
    CHECK(container->GetEntries()[0].uOffset == 48 + 2 * 32);
    CHECK(container->GetEntries()[0].uSize == 3);
    CHECK(container->GetEntries()[1].uOffset == 48 + 2 * 32 + 3);
    CHECK(container->GetEntries()[1].uSize == 0);
    CHECK(container->GetEntries()[1].uId == 0x80000001);
    REQUIRE(container->FindName(5) != nullptr);
    CHECK(*container->FindName(5) == ".geometry");
    CHECK(container->GetNames()[0].uUnknown8 == 1);
    CHECK(container->FindName(6)->empty());
}

TEST_CASE("container writer handles an empty container")
{
    std::string strError;
    const auto built = BuildContainer({}, {}, strError);
    REQUIRE(built.has_value());
    CHECK(built->size() == 48);
    CHECK(CContainer::Parse(*built, strError).has_value());
}

TEST_CASE("container writer rejects a name with a zero byte")
{
    const std::vector<SContainerName> vecNames = {{1, 1, std::string("a\0b", 3)}};
    std::string strError;
    CHECK_FALSE(BuildContainer({}, vecNames, strError).has_value());
    CHECK(strError == "name contains a zero byte");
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

TEST_CASE("block types have names, other values none")
{
    using amber::formats::BlockTypeName;
    using amber::formats::EBlockType;
    CHECK(std::string(BlockTypeName(static_cast<std::uint32_t>(EBlockType::HEADER))) == "header");
    CHECK(std::string(BlockTypeName(static_cast<std::uint32_t>(EBlockType::OBJECT))) == "object");
    CHECK(std::string(BlockTypeName(static_cast<std::uint32_t>(EBlockType::VALUE_TABLE))) == "value table");
    CHECK(BlockTypeName(0x80000000U) == nullptr);
    CHECK(BlockTypeName(0) == nullptr);
}
