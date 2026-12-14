/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_list.hpp
 * Purpose: The textures of a level as rows of a table: built from the list of
 *          the level, filtered by a text and sorted by a column.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/textures.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace amber::toolkit
{

struct STextureRow
{
    // Position in SLevelTextureList::vecTextures, the order of the directory.
    std::size_t uIndex = 0;
    std::uint32_t uId = 0;
    // Empty if no material names the texture.
    std::string strName;
    std::uint32_t uWidth = 0;
    std::uint32_t uHeight = 0;
    std::uint32_t uBitsPerTexel = 0;
    bool bPalette = false;
};

enum class ETextureColumn
{
    INDEX,
    NAME,
    ID,
    SIZE,
    BITS,
};

// One row per texture, in the order of the list.
std::vector<STextureRow> BuildTextureRows(const SLevelTextureList& list);

// True if strText is part of the name or of the ID as eight hex digits; case
// does not matter. An empty text matches every row.
bool MatchesTextureFilter(const STextureRow& row, std::string_view strText);

// Positions in rows of the rows that match, in the order of rows.
std::vector<std::size_t> FilterTextureRows(const std::vector<STextureRow>& rows, std::string_view strText);

// Sorts by the column; rows that are equal there keep the order of the list.
// Names are compared without case, and textures without a name come after the
// named ones when ascending. Sizes are compared by their number of texels, then
// by the width.
void SortTextureRows(std::vector<STextureRow>& rows, ETextureColumn eColumn, bool bAscending);

} // namespace amber::toolkit
