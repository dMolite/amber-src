/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_fields.hpp
 * Purpose: Building blocks of the entry details: numbers, floats and IDs as
 *          text, fields that refer to blocks, and tables.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "math/vector.hpp"
#include "toolkit/entry_details.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace amber::toolkit::fields
{

// Eight hexadecimal digits.
std::string Hex(std::uint32_t uValue);

// The name of a block type, or its number in hexadecimal digits.
std::string TypeName(std::uint32_t uType);

// A field that refers to the block uId; 0 means none.
SEntryField Reference(const formats::CContainer& container, std::string strLabel, std::uint32_t uId);

SEntryField Number(std::string strLabel, std::size_t uValue);

// The shortest text that reads back as the same float.
std::string Float(float flValue);

// The words in hexadecimal digits, separated by spaces.
template <std::size_t COUNT> std::string HexWords(const std::array<std::uint32_t, COUNT>& words)
{
    std::string strText;
    for (const std::uint32_t uWord : words)
    {
        if (!strText.empty())
        {
            strText += ' ';
        }
        strText += Hex(uWord);
    }
    return strText;
}

// A new table of the block, cells reserved for uRows rows; nothing for an empty
// list, which gets no table.
SEntryTable* AddTable(std::vector<SEntryTable>& vecTables, std::string strTitle,
                      std::initializer_list<const char*> columns, std::size_t uRows);

// x, y and z in one text, separated by commas.
std::string VectorText(const SVector3& vector);

// x, y and z as three cells.
void AddCells(std::vector<std::string>& vecCells, const SVector3& vector);

} // namespace amber::toolkit::fields
