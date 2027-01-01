/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_structure.hpp
 * Purpose: How the blocks of a level file belong together: each placement of
 *          the region with its class and property set, and the object it shows
 *          with geometry, mapping and their materials.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/region.hpp"
#include "formats/value_table.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace amber::toolkit
{

// The region of a level and the value table it names.
struct SRegionWithTable
{
    std::uint32_t uRegionId = 0;
    formats::SRegion region;
    std::uint32_t uValueTableId = 0;
    formats::SValueTable table;
};

// Returns nothing and a reason in strError if the level has no readable region
// or value table.
std::optional<SRegionWithTable> ReadRegionWithTable(const formats::CContainer& level, std::string& strError);

// The objects whose placements name the placement of another object in the
// property Mesh, with the ID of that object: the template they are a copy of.
// The case of the name does not count; a name that no placement has is left
// out. The first placement of an object with a template decides. See
// docs/formats/skeleton.md.
std::unordered_map<std::uint32_t, std::uint32_t>
FindModelTemplates(const formats::CContainer& level, const std::vector<formats::SPlacement>& vecPlacements,
                   const formats::SValueTable& table);

// What an object block refers to. An ID of 0 means none.
struct SLevelObject
{
    std::uint32_t uObjectId = 0;
    std::uint32_t uGeometryId = 0;
    std::uint32_t uMappingId = 0;
    // The material of the geometry (polygon models only) and of the mapping.
    std::uint32_t uGeometryMaterialId = 0;
    std::uint32_t uMappingMaterialId = 0;
    // Positions in SLevelStructure::vecPlacements of the placements that show
    // the object, in the order of the region.
    std::vector<std::size_t> vecPlacements;
    // Why the object or one of its parts cannot be read; empty if all can.
    std::string strError;
};

struct SLevelPlacement
{
    formats::SPlacement placement;
    // The name of the key; empty with bNamed false if it has none.
    std::string strName;
    bool bNamed = false;
    // The property Class of the property set, empty if there is none.
    std::string strClass;
    // Position of the object in SLevelStructure::vecObjects.
    std::size_t uObject = 0;
};

struct SLevelStructure
{
    std::uint32_t uRegionId = 0;
    std::uint32_t uValueTableId = 0;
    formats::SValueTable table;
    // In the order of the region.
    std::vector<SLevelPlacement> vecPlacements;
    // In the order of their first placement.
    std::vector<SLevelObject> vecObjects;
    std::unordered_map<std::uint32_t, std::size_t> objectsById;
    // See FindModelTemplates.
    std::unordered_map<std::uint32_t, std::uint32_t> modelTemplates;
};

// Reads the region, the value table and every object the region places, with
// its geometry and mapping. A part that cannot be read leaves its reason in
// the object. Returns nothing and a reason in strError without region or value
// table.
std::optional<SLevelStructure> ReadLevelStructure(const formats::CContainer& level, std::string& strError);

// The same for a region and value table already read from level.
SLevelStructure BuildLevelStructure(const formats::CContainer& level, SRegionWithTable regionWithTable);

} // namespace amber::toolkit
