/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    object.cpp
 * Purpose: Parser of the object blocks.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/object.hpp"

#include "formats/binary_read.hpp"

#include <cstddef>

namespace amber::formats
{

namespace
{

// Key, geometry, mapping and four values that are always 0.
constexpr std::size_t OBJECT_SIZE = 28;
constexpr std::size_t GEOMETRY_OFFSET = 4;
constexpr std::size_t MAPPING_OFFSET = 8;

} // namespace

std::optional<SObjectBlock> ParseObject(std::span<const std::uint8_t> data, std::string& strError)
{
    if (data.size() != OBJECT_SIZE)
    {
        strError = "object block has " + std::to_string(data.size()) + " bytes instead of 28";
        return std::nullopt;
    }
    return SObjectBlock{ReadU32(data, 0), ReadU32(data, GEOMETRY_OFFSET), ReadU32(data, MAPPING_OFFSET)};
}

} // namespace amber::formats
