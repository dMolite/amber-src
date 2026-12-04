/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    object.hpp
 * Purpose: Reads object blocks of the level container, which tie a geometry
 *          and a mapping together.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace amber::formats
{

struct SObjectBlock
{
    // The same key as the directory entry of the object.
    std::uint32_t uKey;
    // Block ID of the geometry.
    std::uint32_t uGeometryId;
    // Block ID of the mapping, 0 if the object has none.
    std::uint32_t uMappingId;
};

// The referenced blocks are not checked here, as the parser does not see the
// container. Returns nothing and a reason in strError if the block does not have
// the size of an object block.
std::optional<SObjectBlock> ParseObject(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
