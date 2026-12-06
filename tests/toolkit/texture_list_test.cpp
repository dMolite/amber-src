/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_list_test.cpp
 * Purpose: Tests of the rows of the texture list and of filtering and sorting
 *          them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/texture_directory.hpp"
#include "toolkit/texture_list.hpp"
#include "toolkit/textures.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

// Three textures: a named 8 bit one with palette, one without name and a
// 16 bit one without palette.
struct STestList
{
    std::vector<formats::STextureRecord> vecRecords = {
        {0, 64, 64, 64, 8, 0, 0, 0x00000030, 0},
        {0, 32, 128, 64, 8, 0, 1, 0x00000010, 0},
        {0, 128, 32, 256, 16, 0, formats::NO_PALETTE, 0x00000020, 0},
    };
    toolkit::SLevelTextureList list;

    STestList()
    {
        list.vecTextures = {{vecRecords.data(), "Map\\Rock.bmp", "Rock"},
                            {&vecRecords[1], "", "00000010"},
                            {&vecRecords[2], "map\\leaf.bmp", "leaf"}};
    }
};

std::vector<std::size_t> Order(const std::vector<toolkit::STextureRow>& rows)
{
    std::vector<std::size_t> vecOrder;
    for (const toolkit::STextureRow& row : rows)
    {
        vecOrder.push_back(row.uIndex);
    }
    return vecOrder;
}

} // namespace

TEST_CASE("each texture of the list becomes a row")
{
    const STestList test;
    const auto rows = toolkit::BuildTextureRows(test.list);
    REQUIRE(rows.size() == 3);
    CHECK(rows[0].uId == 0x30);
    CHECK(rows[0].strName == "Map\\Rock.bmp");
    CHECK(rows[0].uWidth == 64);
    CHECK(rows[0].bPalette);
    CHECK(rows[2].uBitsPerTexel == 16);
    CHECK_FALSE(rows[2].bPalette);
}

TEST_CASE("textures are filtered by name or ID")
{
    const STestList test;
    const auto rows = toolkit::BuildTextureRows(test.list);
    CHECK(toolkit::FilterTextureRows(rows, "") == std::vector<std::size_t>{0, 1, 2});
    CHECK(toolkit::FilterTextureRows(rows, "ROCK") == std::vector<std::size_t>{0});
    CHECK(toolkit::FilterTextureRows(rows, "00000010") == std::vector<std::size_t>{1});
    CHECK(toolkit::FilterTextureRows(rows, "bmp") == std::vector<std::size_t>{0, 2});
    CHECK(toolkit::FilterTextureRows(rows, "stone").empty());
}

TEST_CASE("textures are sorted by a column")
{
    const STestList test;
    auto rows = toolkit::BuildTextureRows(test.list);

    // Without case, the texture without a name last.
    toolkit::SortTextureRows(rows, toolkit::ETextureColumn::NAME, true);
    CHECK(Order(rows) == std::vector<std::size_t>{2, 0, 1});
    toolkit::SortTextureRows(rows, toolkit::ETextureColumn::NAME, false);
    CHECK(Order(rows) == std::vector<std::size_t>{1, 0, 2});

    toolkit::SortTextureRows(rows, toolkit::ETextureColumn::ID, true);
    CHECK(Order(rows) == std::vector<std::size_t>{1, 2, 0});

    // All three have 4096 texels; the width decides.
    toolkit::SortTextureRows(rows, toolkit::ETextureColumn::SIZE, true);
    CHECK(Order(rows) == std::vector<std::size_t>{1, 0, 2});

    // Equal bits keep the order of the list.
    toolkit::SortTextureRows(rows, toolkit::ETextureColumn::BITS, false);
    CHECK(Order(rows) == std::vector<std::size_t>{2, 0, 1});

    toolkit::SortTextureRows(rows, toolkit::ETextureColumn::INDEX, true);
    CHECK(Order(rows) == std::vector<std::size_t>{0, 1, 2});
}
