/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    region.hpp
 * Purpose: Reads the region block of a level, the list of placements that says
 *          where each object stands.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

// One occurrence of an object in the level.
struct SPlacement
{
    // Block ID of the object that gives the appearance.
    std::uint32_t uObjectId;
    // Key of the name of this placement in the name table.
    std::uint32_t uNameKey;
    // A point of the model appears at R * (flScale * point) + position, with Z
    // as the up axis.
    SVector3 position;
    // Three angles in radians. The order in which they apply is not known yet.
    SVector3 rotation;
    // Always positive.
    float flScale;
    // Number of the property set in the value table, 0 if there is none.
    std::uint32_t uPropertySet;
};

struct SRegion
{
    std::vector<SPlacement> vecPlacements;
    // Block ID of the value table.
    std::uint32_t uValueTableId = 0;
};

// Parses a region block. The references to other blocks are not checked, as the
// parser does not see the container. Returns nothing and a reason in strError
// for damaged data.
std::optional<SRegion> ParseRegion(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
