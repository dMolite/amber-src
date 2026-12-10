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
#include "toolkit/scene_blocks.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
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
            return formats::CompareIgnoringCase(a.strName, b.strName);
        case EEntryColumn::RESOLVED:
            if (a.strResolved.empty() != b.strResolved.empty())
            {
                return a.strResolved.empty() ? 1 : -1;
            }
            return formats::CompareIgnoringCase(a.strResolved, b.strResolved);
        case EEntryColumn::KIND:
            return formats::CompareIgnoringCase(a.strKind, b.strKind);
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

void AddSceneNames(std::vector<SEntryRow>& rows, const formats::CContainer& container, const SSceneIndex& scene)
{
    for (SEntryRow& row : rows)
    {
        if (const SSceneBlockInfo* pInfo = scene.FindByEntry(row.uId))
        {
            row.strResolved = pInfo->strName;
            row.strKind = SceneBlockKindName(pInfo->kind);
            continue;
        }
        const formats::SContainerEntry* pEntry = container.FindById(row.uId);
        const std::string* pName = pEntry != nullptr ? container.FindName(pEntry->uKey) : nullptr;
        if (pName == nullptr)
        {
            continue;
        }
        if (formats::EqualsIgnoringCase(*pName, "Header"))
        {
            row.strKind = "header";
        }
        else if (formats::EqualsIgnoringCase(*pName, "Partitions"))
        {
            row.strKind = "boxes";
        }
        else if (formats::ContainsIgnoringCase(*pName, "Hierarchy"))
        {
            row.strKind = "tree";
        }
    }
}

bool MatchesEntryFilter(const SEntryRow& row, const SEntryFilter& filter)
{
    if (!filter.vecTypes.empty() &&
        std::find(filter.vecTypes.begin(), filter.vecTypes.end(), row.uType) == filter.vecTypes.end())
    {
        return false;
    }
    if (filter.strText.empty() || formats::ContainsIgnoringCase(row.strName, filter.strText) ||
        formats::ContainsIgnoringCase(row.strResolved, filter.strText) ||
        formats::ContainsIgnoringCase(row.strKind, filter.strText))
    {
        return true;
    }
    // IDs and keys as the table shows them.
    char szHex[9];
    std::snprintf(szHex, sizeof(szHex), "%08X", row.uId);
    if (formats::ContainsIgnoringCase(szHex, filter.strText))
    {
        return true;
    }
    std::snprintf(szHex, sizeof(szHex), "%08X", row.uKey);
    return formats::ContainsIgnoringCase(szHex, filter.strText);
}

std::vector<std::size_t> FilterEntryRows(const std::vector<SEntryRow>& rows, const SEntryFilter& filter)
{
    std::vector<std::size_t> vecMatches;
    vecMatches.reserve(rows.size());
    for (std::size_t uPosition = 0; uPosition < rows.size(); ++uPosition)
    {
        if (MatchesEntryFilter(rows[uPosition], filter))
        {
            vecMatches.push_back(uPosition);
        }
    }
    return vecMatches;
}

std::vector<STypeCount> CountEntryTypes(const std::vector<SEntryRow>& rows)
{
    std::map<std::uint32_t, std::size_t> counts;
    for (const SEntryRow& row : rows)
    {
        ++counts[row.uType];
    }
    std::vector<STypeCount> vecCounts;
    vecCounts.reserve(counts.size());
    for (const auto& [uType, uCount] : counts)
    {
        vecCounts.push_back({uType, uCount});
    }
    return vecCounts;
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
