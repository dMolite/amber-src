/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    value_table.hpp
 * Purpose: Reads the value table of a level, which holds the properties of the
 *          placements as trees of named values.
 * Source:  Format derived from our own analysis, see docs/formats/valuetable.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace amber::formats
{

struct STableString
{
    std::string strText;
    // How often values use the string as their name or their text. A few strings
    // do not follow this rule.
    std::uint32_t uUseCount;
};

// The members of a group, as numbers of values. All are smaller than the number
// of the group itself, so following them always ends.
using ValueGroup = std::vector<std::uint32_t>;

struct SValue
{
    // Number of the string that names the value.
    std::uint32_t uName;
    // Running use counter of the name string, see docs/formats/valuetable.md.
    // A reader does not need it.
    std::uint32_t uCounter;
    // Truth value, integer, float, text or group, as stored in the file.
    std::variant<bool, std::int32_t, float, std::string, ValueGroup> content;
};

struct SValueTable
{
    std::vector<STableString> vecStrings;
    // The position of a value is its number. Placements name their property set
    // with it, 0 meaning none.
    std::vector<SValue> vecValues;
};

// Parses a value table. All references in the result are validated, and no value
// belongs to more than one group. Returns nothing and a reason in strError for
// damaged data.
std::optional<SValueTable> ParseValueTable(std::span<const std::uint8_t> data, std::string& strError);

// Returns the direct member with this name of the group with the number uGroup.
// Returns nullptr if there is no such member or uGroup is not a group.
const SValue* FindMember(const SValueTable& table, std::uint32_t uGroup, std::string_view strName);

// The content of the member strName of a group if it is of type T (bool,
// std::int32_t, float or std::string), nullptr otherwise.
template <typename T> const T* FindMemberAs(const SValueTable& table, std::uint32_t uGroup, std::string_view strName)
{
    const SValue* pValue = FindMember(table, uGroup, strName);
    return pValue != nullptr ? std::get_if<T>(&pValue->content) : nullptr;
}

} // namespace amber::formats
