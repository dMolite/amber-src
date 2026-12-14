/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_region.hpp
 * Purpose: A region with its value table that places the object of
 *          MakeObjectContainer, for the tests of the structure of a level.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "support/object_container.hpp"
#include "toolkit/level_structure.hpp"

#include <cstdint>
#include <string>

namespace amber::tests
{

struct SLevelRegionIds
{
    static constexpr std::uint32_t REGION = 0x80000001;
    static constexpr std::uint32_t VALUE_TABLE = 0x80000002;
    // An object that is not in the file.
    static constexpr std::uint32_t MISSING_OBJECT = 99;
    // A key without a name.
    static constexpr std::uint32_t NAMELESS_KEY = 77;
};

// Three placements: the rock with the class CInstance and property set 2, an
// object that is not in the file without property set, and the rock again
// with a key without a name and property set 3, which has no class.
inline toolkit::SRegionWithTable MakeLevelRegion()
{
    using SIds = SObjectContainerIds;
    toolkit::SRegionWithTable result;
    result.uRegionId = SLevelRegionIds::REGION;
    result.uValueTableId = SLevelRegionIds::VALUE_TABLE;
    result.table.vecStrings = {{"Set", 1}, {"Class", 1}};
    result.table.vecValues = {
        {0, 0, std::string("unused")},
        {1, 0, std::string("CInstance")},
        {0, 0, formats::ValueGroup{1}},
        {0, 0, formats::ValueGroup{}},
    };
    result.region.vecPlacements = {
        {SIds::OBJECT, SIds::OBJECT_KEY, {1, 2, 3}, {}, 1.0F, 2},
        {SLevelRegionIds::MISSING_OBJECT, SIds::OBJECT_KEY, {}, {}, 1.0F, 0},
        {SIds::OBJECT, SLevelRegionIds::NAMELESS_KEY, {}, {}, 2.0F, 3},
    };
    return result;
}

} // namespace amber::tests
