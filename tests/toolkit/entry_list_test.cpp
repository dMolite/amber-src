/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_list_test.cpp
 * Purpose: Tests of the rows of the entry list, of sorting and filtering them,
 *          of counting their types and of the names of scene blocks.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "toolkit/entry_list.hpp"
#include "toolkit/scene_blocks.hpp"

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

TEST_CASE("the filter text matches name, ID or key without case")
{
    const std::vector<SEntryRow> rows = BuildEntryRows(MakeContainer());
    amber::toolkit::SEntryFilter filter;

    filter.strText = "ROCK";
    CHECK(amber::toolkit::FilterEntryRows(rows, filter) == std::vector<std::size_t>{0, 1});

    // The ID of the third entry, as the table shows it.
    filter.strText = "80000002";
    CHECK(amber::toolkit::FilterEntryRows(rows, filter) == std::vector<std::size_t>{2});

    // Key 30 is 0000001E; only the unnamed entry has it.
    filter.strText = "1e";
    CHECK(amber::toolkit::FilterEntryRows(rows, filter) == std::vector<std::size_t>{3});

    filter.strText = "nothing like this";
    CHECK(amber::toolkit::FilterEntryRows(rows, filter).empty());

    filter.strText.clear();
    CHECK(amber::toolkit::FilterEntryRows(rows, filter).size() == 4);
}

TEST_CASE("the filter keeps only the chosen types, together with the text")
{
    const std::vector<SEntryRow> rows = BuildEntryRows(MakeContainer());
    amber::toolkit::SEntryFilter filter;
    filter.vecTypes = {GEOMETRY};
    CHECK(amber::toolkit::FilterEntryRows(rows, filter) == std::vector<std::size_t>{1, 3});

    filter.strText = "rock";
    CHECK(amber::toolkit::FilterEntryRows(rows, filter) == std::vector<std::size_t>{1});

    filter.vecTypes = {OBJECT, GEOMETRY};
    CHECK(amber::toolkit::FilterEntryRows(rows, filter) == std::vector<std::size_t>{0, 1});
}

TEST_CASE("the types are counted in the order of their value")
{
    const auto counts = amber::toolkit::CountEntryTypes(BuildEntryRows(MakeContainer()));
    REQUIRE(counts.size() == 2);
    CHECK(counts[0].uType == OBJECT);
    CHECK(counts[0].uCount == 2);
    CHECK(counts[1].uType == GEOMETRY);
    CHECK(counts[1].uCount == 2);
}

TEST_CASE("the rows of a scene get the resolved names and kinds of its blocks")
{
    const std::vector<formats::SContainerBlock> vecBlocks = {
        {1, 0, 0x80000001, std::vector<std::uint8_t>(4)},  {2, 0, 0x80000002, std::vector<std::uint8_t>(4)},
        {3, 0, 0x80000003, std::vector<std::uint8_t>(36)}, {4, 0, 0x80000004, std::vector<std::uint8_t>(36)},
        {5, 0, 0x80000005, std::vector<std::uint8_t>(36)},
    };
    const std::vector<formats::SContainerName> vecNames = {
        {1, 0, "Header"}, {2, 0, "TriggerHierarchy"}, {3, 0, "00000011"}, {4, 0, "00000022"}, {5, 0, "00000033"}};
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    const auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);

    namespace toolkit = amber::toolkit;
    toolkit::SSceneIndex scene;
    scene.vecBlocks = {
        {{0x11, 0x80000003}, "Rock", toolkit::ESceneName::PLACEMENT, "", toolkit::ESceneBlockKind::TRANSFORM, {}},
        {{0x22, 0x80000004},
         "TrigDoor",
         toolkit::ESceneName::PLACEMENT,
         "CLocationTrigger",
         toolkit::ESceneBlockKind::TRIGGER,
         {}},
        {{0x33, 0x80000005}, "", toolkit::ESceneName::UNKNOWN, "", toolkit::ESceneBlockKind::TRANSFORM, {}},
    };
    for (std::size_t uBlock = 0; uBlock < scene.vecBlocks.size(); ++uBlock)
    {
        scene.byEntry.emplace(scene.vecBlocks[uBlock].block.uEntryId, uBlock);
    }

    std::vector<SEntryRow> rows = BuildEntryRows(*container);
    toolkit::AddSceneNames(rows, *container, scene);
    CHECK(rows[0].strKind == "header");
    CHECK(rows[1].strKind == "tree");
    CHECK(rows[2].strResolved == "Rock");
    CHECK(rows[2].strKind == "transform");
    CHECK(rows[3].strKind == "trigger");
    CHECK(rows[4].strResolved.empty());

    CHECK(toolkit::FilterEntryRows(rows, {"rock", {}}) == std::vector<std::size_t>{2});
    CHECK(toolkit::FilterEntryRows(rows, {"TRIGGER", {}}) == std::vector<std::size_t>{1, 3});

    // Blocks without a resolved name come last.
    SortEntryRows(rows, EEntryColumn::RESOLVED, true);
    CHECK(Indices(rows) == std::vector<std::size_t>{2, 3, 0, 1, 4});
    SortEntryRows(rows, EEntryColumn::KIND, true);
    CHECK(Indices(rows) == std::vector<std::size_t>{0, 2, 4, 1, 3});
}
