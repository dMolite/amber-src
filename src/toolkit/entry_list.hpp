/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_list.hpp
 * Purpose: The entries of a container as rows of a list, with their name, and
 *          sorting by any column. Used by the entry table of the explorer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace amber::toolkit
{

struct SEntryRow
{
    // Position in the directory, the order of the file.
    std::size_t uIndex = 0;
    std::uint32_t uId = 0;
    std::uint32_t uType = 0;
    std::uint32_t uKey = 0;
    std::uint32_t uOffset = 0;
    std::uint32_t uSize = 0;
    // The name of the key; empty with bNamed false if it has none.
    std::string strName;
    bool bNamed = false;
    // In a scene: the name of the placement or part the block belongs to,
    // empty if not known, and the kind of the block, such as "trigger".
    std::string strResolved;
    std::string strKind;
};

enum class EEntryColumn
{
    INDEX,
    ID,
    TYPE,
    NAME,
    KEY,
    OFFSET,
    SIZE,
    RESOLVED,
    KIND,
};

// One row per entry, in the order of the directory.
std::vector<SEntryRow> BuildEntryRows(const formats::CContainer& container);

struct SSceneIndex;

// Fills strResolved and strKind of the rows of a scene file.
void AddSceneNames(std::vector<SEntryRow>& rows, const formats::CContainer& container, const SSceneIndex& scene);

struct SEntryFilter
{
    // Part of the name, the resolved name or the kind, or of the ID or key as
    // eight hex digits; case does not matter. Empty matches every row.
    std::string strText;
    // Block types to show; empty shows all.
    std::vector<std::uint32_t> vecTypes;
};

bool MatchesEntryFilter(const SEntryRow& row, const SEntryFilter& filter);

// Positions in rows of the rows that match, in the order of rows.
std::vector<std::size_t> FilterEntryRows(const std::vector<SEntryRow>& rows, const SEntryFilter& filter);

struct STypeCount
{
    std::uint32_t uType = 0;
    std::size_t uCount = 0;
};

// The block types that occur, ordered by their value, with their number.
std::vector<STypeCount> CountEntryTypes(const std::vector<SEntryRow>& rows);

// Sorts by the column; rows that are equal there keep the order of the
// directory. Names are compared without case, and entries without a name come
// after the named ones when ascending; the same holds for resolved names.
void SortEntryRows(std::vector<SEntryRow>& rows, EEntryColumn eColumn, bool bAscending);

} // namespace amber::toolkit
