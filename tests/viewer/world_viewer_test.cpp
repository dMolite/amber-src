/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_viewer_test.cpp
 * Purpose: Tests for finding placements by name.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/world_viewer.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace
{

std::vector<amber::SPlacementRow> MakeRows(const std::vector<std::string>& vecNames)
{
    std::vector<amber::SPlacementRow> vecRows;
    for (const std::string& strName : vecNames)
    {
        vecRows.push_back({.strName = strName, .strClass = {}, .strSearch = {}});
    }
    return vecRows;
}

} // namespace

TEST_CASE("a placement is found by its whole name before those that only contain it")
{
    const auto vecRows = MakeRows({"BigTree", "tree", "Rock", "Tree"});
    auto match = amber::FindPlacementRow(vecRows, "TREE", std::nullopt);
    REQUIRE(match);
    CHECK(match->uPlacement == 1);
    CHECK(match->uNumber == 1);
    CHECK(match->uCount == 2);

    // Only a part of a name.
    match = amber::FindPlacementRow(vecRows, "igt", std::nullopt);
    REQUIRE(match);
    CHECK(match->uPlacement == 0);
    CHECK(match->uCount == 1);

    CHECK_FALSE(amber::FindPlacementRow(vecRows, "chair", std::nullopt));
    CHECK_FALSE(amber::FindPlacementRow({}, "tree", std::nullopt));
}

TEST_CASE("asking again goes through all placements that fit and starts over")
{
    const auto vecRows = MakeRows({"tree", "rock", "tree", "tree"});
    std::optional<std::size_t> selected;
    std::vector<std::size_t> vecFound;
    for (int i = 0; i < 4; ++i)
    {
        const auto match = amber::FindPlacementRow(vecRows, "tree", selected);
        REQUIRE(match);
        CHECK(match->uCount == 3);
        selected = match->uPlacement;
        vecFound.push_back(match->uPlacement);
    }
    CHECK(vecFound == std::vector<std::size_t>{0, 2, 3, 0});

    // From a placement of another name on.
    const auto match = amber::FindPlacementRow(vecRows, "tree", 1);
    REQUIRE(match);
    CHECK(match->uPlacement == 2);
    CHECK(match->uNumber == 2);
}
