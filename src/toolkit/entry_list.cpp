/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_list.cpp
 * Purpose: Rows and sorting of the entry list, see entry_list.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/entry_list.hpp"

#include "formats/text.hpp"

#include <algorithm>
#include <utility>

namespace amber::toolkit
{

namespace
{

// -1, 0 or 1 like a three-way comparison, for the chosen column only.
int CompareColumn(const SEntryRow& a, const SEntryRow& b, EEntryColumn eColumn)
{
    const auto Compare = [](auto valueA, auto valueB) { return valueA < valueB ? -1 : (valueB < valueA ? 1 : 0); };
    switch (eColumn)
    {
        case EEntryColumn::INDEX:
            return Compare(a.uIndex, b.uIndex);
        case EEntryColumn::ID:
            return Compare(a.uId, b.uId);
        case EEntryColumn::TYPE:
            return Compare(a.uType, b.uType);
        case EEntryColumn::KEY:
            return Compare(a.uKey, b.uKey);
        case EEntryColumn::OFFSET:
            return Compare(a.uOffset, b.uOffset);
        case EEntryColumn::SIZE:
            return Compare(a.uSize, b.uSize);
        case EEntryColumn::NAME:
            if (a.bNamed != b.bNamed)
            {
                return a.bNamed ? -1 : 1;
            }
            if (formats::LessIgnoringCase(a.strName, b.strName))
            {
                return -1;
            }
            return formats::LessIgnoringCase(b.strName, a.strName) ? 1 : 0;
    }
    return 0;
}

} // namespace

std::vector<SEntryRow> BuildEntryRows(const formats::CContainer& container)
{
    const std::vector<formats::SContainerEntry>& entries = container.GetEntries();
    std::vector<SEntryRow> rows;
    rows.reserve(entries.size());
    for (std::size_t uIndex = 0; uIndex < entries.size(); ++uIndex)
    {
        const formats::SContainerEntry& entry = entries[uIndex];
        SEntryRow row;
        row.uIndex = uIndex;
        row.uId = entry.uId;
        row.uType = entry.uType;
        row.uKey = entry.uKey;
        row.uOffset = entry.uOffset;
        row.uSize = entry.uSize;
        if (const std::string* pName = container.FindName(entry.uKey))
        {
            row.strName = *pName;
            row.bNamed = true;
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

void SortEntryRows(std::vector<SEntryRow>& rows, EEntryColumn eColumn, bool bAscending)
{
    std::sort(rows.begin(), rows.end(),
              [eColumn, bAscending](const SEntryRow& a, const SEntryRow& b)
              {
                  const int iOrder = CompareColumn(a, b, eColumn);
                  if (iOrder != 0)
                  {
                      return bAscending ? iOrder < 0 : iOrder > 0;
                  }
                  // Equal rows stay in the order of the directory either way.
                  return a.uIndex < b.uIndex;
              });
}

} // namespace amber::toolkit
