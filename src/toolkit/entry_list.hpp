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
};

// One row per entry, in the order of the directory.
std::vector<SEntryRow> BuildEntryRows(const formats::CContainer& container);

// Sorts by the column; rows that are equal there keep the order of the
// directory. Names are compared without case, and entries without a name come
// after the named ones when ascending.
void SortEntryRows(std::vector<SEntryRow>& rows, EEntryColumn eColumn, bool bAscending);

} // namespace amber::toolkit
