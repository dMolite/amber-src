/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_list_test.cpp
 * Purpose: Tests of the rows of the entry list and of sorting them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "toolkit/entry_list.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace formats = amber::formats;
using amber::toolkit::BuildEntryRows;
using amber::toolkit::EEntryColumn;
using amber::toolkit::SEntryRow;
using amber::toolkit::SortEntryRows;

namespace
{

constexpr auto OBJECT = static_cast<std::uint32_t>(formats::EBlockType::OBJECT);
constexpr auto GEOMETRY = static_cast<std::uint32_t>(formats::EBlockType::GEOMETRY);

// Four entries: two share the key of "rock", one has the name "Tree" and one
// has no name. Sizes 8, 4, 12 and 4.
formats::CContainer MakeContainer()
{
    const std::vector<formats::SContainerBlock> vecBlocks = {
        {10, OBJECT, 0x80000000, std::vector<std::uint8_t>(8)},
        {10, GEOMETRY, 0x80000001, std::vector<std::uint8_t>(4)},
        {20, OBJECT, 0x80000002, std::vector<std::uint8_t>(12)},
        {30, GEOMETRY, 0x80000003, std::vector<std::uint8_t>(4)},
    };
    const std::vector<formats::SContainerName> vecNames = {{10, 0, "rock"}, {20, 0, "Tree"}};
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);
    return std::move(*container);
}

std::vector<std::size_t> Indices(const std::vector<SEntryRow>& rows)
{
    std::vector<std::size_t> vecIndices;
    for (const SEntryRow& row : rows)
    {
        vecIndices.push_back(row.uIndex);
    }
    return vecIndices;
}

} // namespace

TEST_CASE("every entry becomes a row with its name")
{
    const formats::CContainer container = MakeContainer();
    const std::vector<SEntryRow> rows = BuildEntryRows(container);
    REQUIRE(rows.size() == 4);

    CHECK(rows[0].uIndex == 0);
    CHECK(rows[0].uId == 0x80000000);
    CHECK(rows[0].uType == OBJECT);
    CHECK(rows[0].uKey == 10);
    CHECK(rows[0].uSize == 8);
    CHECK(rows[0].uOffset == container.GetEntries()[0].uOffset);
    CHECK(rows[0].bNamed);
    CHECK(rows[0].strName == "rock");
    CHECK(rows[1].strName == "rock");
    CHECK(rows[2].strName == "Tree");
    CHECK_FALSE(rows[3].bNamed);
    CHECK(rows[3].strName.empty());
}

TEST_CASE("sorting by size keeps equal rows in directory order")
{
    std::vector<SEntryRow> rows = BuildEntryRows(MakeContainer());
    SortEntryRows(rows, EEntryColumn::SIZE, true);
    CHECK(Indices(rows) == std::vector<std::size_t>{1, 3, 0, 2});

    SortEntryRows(rows, EEntryColumn::SIZE, false);
    CHECK(Indices(rows) == std::vector<std::size_t>{2, 0, 1, 3});
}

TEST_CASE("sorting by name ignores case and puts unnamed entries last")
{
    std::vector<SEntryRow> rows = BuildEntryRows(MakeContainer());
    SortEntryRows(rows, EEntryColumn::NAME, true);
    CHECK(Indices(rows) == std::vector<std::size_t>{0, 1, 2, 3});

    SortEntryRows(rows, EEntryColumn::NAME, false);
    CHECK(Indices(rows) == std::vector<std::size_t>{3, 2, 0, 1});
}

TEST_CASE("sorting by type and back by index")
{
    std::vector<SEntryRow> rows = BuildEntryRows(MakeContainer());
    SortEntryRows(rows, EEntryColumn::TYPE, true);
    CHECK(Indices(rows) == std::vector<std::size_t>{0, 2, 1, 3});

    SortEntryRows(rows, EEntryColumn::INDEX, true);
    CHECK(Indices(rows) == std::vector<std::size_t>{0, 1, 2, 3});
}
