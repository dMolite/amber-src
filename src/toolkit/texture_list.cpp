/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_list.cpp
 * Purpose: The textures of a level as rows of a table, see texture_list.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/texture_list.hpp"

#include "formats/text.hpp"

#include <algorithm>
#include <cstdio>

namespace amber::toolkit
{

namespace
{

// -1, 0 or 1 like a three-way comparison, for the chosen column only.
int CompareColumn(const STextureRow& a, const STextureRow& b, ETextureColumn eColumn)
{
    const auto Compare = [](auto valueA, auto valueB) { return valueA < valueB ? -1 : (valueB < valueA ? 1 : 0); };
    switch (eColumn)
    {
        case ETextureColumn::INDEX:
            return Compare(a.uIndex, b.uIndex);
        case ETextureColumn::ID:
            return Compare(a.uId, b.uId);
        case ETextureColumn::BITS:
            return Compare(a.uBitsPerTexel, b.uBitsPerTexel);
        case ETextureColumn::SIZE:
            if (const int iOrder = Compare(std::uint64_t{a.uWidth} * a.uHeight, std::uint64_t{b.uWidth} * b.uHeight);
                iOrder != 0)
            {
                return iOrder;
            }
            return Compare(a.uWidth, b.uWidth);
        case ETextureColumn::NAME:
            if (a.strName.empty() != b.strName.empty())
            {
                return a.strName.empty() ? 1 : -1;
            }
            return formats::CompareIgnoringCase(a.strName, b.strName);
    }
    return 0;
}

} // namespace

std::vector<STextureRow> BuildTextureRows(const SLevelTextureList& list)
{
    std::vector<STextureRow> rows;
    rows.reserve(list.vecTextures.size());
    for (std::size_t uIndex = 0; uIndex < list.vecTextures.size(); ++uIndex)
    {
        const SLevelTexture& texture = list.vecTextures[uIndex];
        const formats::STextureRecord& record = *texture.pRecord;
        rows.push_back({uIndex, record.uTextureId, texture.strName, record.uWidth, record.uHeight, record.uBitsPerTexel,
                        record.uPalette != formats::NO_PALETTE});
    }
    return rows;
}

bool MatchesTextureFilter(const STextureRow& row, std::string_view strText)
{
    if (formats::ContainsIgnoringCase(row.strName, strText))
    {
        return true;
    }
    // The ID as the table shows it.
    char szHex[9];
    std::snprintf(szHex, sizeof(szHex), "%08X", row.uId);
    return formats::ContainsIgnoringCase(szHex, strText);
}

std::vector<std::size_t> FilterTextureRows(const std::vector<STextureRow>& rows, std::string_view strText)
{
    std::vector<std::size_t> vecMatches;
    vecMatches.reserve(rows.size());
    for (std::size_t uPosition = 0; uPosition < rows.size(); ++uPosition)
    {
        if (MatchesTextureFilter(rows[uPosition], strText))
        {
            vecMatches.push_back(uPosition);
        }
    }
    return vecMatches;
}

void SortTextureRows(std::vector<STextureRow>& rows, ETextureColumn eColumn, bool bAscending)
{
    std::sort(rows.begin(), rows.end(),
              [eColumn, bAscending](const STextureRow& a, const STextureRow& b)
              {
                  const int iOrder = CompareColumn(a, b, eColumn);
                  if (iOrder != 0)
                  {
                      return bAscending ? iOrder < 0 : iOrder > 0;
                  }
                  // Equal rows stay in the order of the list either way.
                  return a.uIndex < b.uIndex;
              });
}

} // namespace amber::toolkit
