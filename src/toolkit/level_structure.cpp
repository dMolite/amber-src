/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_structure.cpp
 * Purpose: How the blocks of a level file belong together, see
 *          level_structure.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/level_structure.hpp"

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/object.hpp"
#include "formats/text.hpp"
#include "toolkit/level.hpp"

#include <format>
#include <utility>
#include <variant>

namespace amber::toolkit
{

namespace
{

// Reads what the object refers to. The geometry is read only for its material,
// which a model of triangles does not have.
SLevelObject ReadObjectLinks(const formats::CContainer& level, std::uint32_t uObjectId)
{
    SLevelObject object;
    object.uObjectId = uObjectId;
    const formats::SContainerEntry* pObject = FindBlock(level, uObjectId, formats::EBlockType::OBJECT);
    if (pObject == nullptr)
    {
        object.strError = std::format("object {:08X} is not in the file", uObjectId);
        return object;
    }
    std::string strError;
    const auto block = formats::ParseObject(level.GetData(*pObject), strError);
    if (!block)
    {
        object.strError = strError;
        return object;
    }
    object.uGeometryId = block->uGeometryId;
    object.uMappingId = block->uMappingId;

    if (const formats::SContainerEntry* pGeometry = FindBlock(level, block->uGeometryId, formats::EBlockType::GEOMETRY))
    {
        // A model of triangles is no polygon geometry and has no material.
        if (const auto geometry = formats::ParseGeometry(level.GetData(*pGeometry), strError))
        {
            object.uGeometryMaterialId = geometry->uMaterialId;
        }
    }
    else if (block->uGeometryId != 0)
    {
        object.strError = std::format("geometry {:08X} is not in the file", block->uGeometryId);
    }

    if (const formats::SContainerEntry* pMapping = FindBlock(level, block->uMappingId, formats::EBlockType::MAPPING))
    {
        if (const auto mapping = formats::ParseMapping(level.GetData(*pMapping), strError))
        {
            object.uMappingMaterialId = mapping->uMaterialId;
        }
        else
        {
            object.strError = "mapping: " + strError;
        }
    }
    else if (block->uMappingId != 0)
    {
        object.strError = std::format("mapping {:08X} is not in the file", block->uMappingId);
    }
    return object;
}

} // namespace

std::unordered_map<std::uint32_t, std::uint32_t>
FindModelTemplates(const formats::CContainer& level, const std::vector<formats::SPlacement>& vecPlacements,
                   const formats::SValueTable& table)
{
    std::unordered_map<std::string, std::uint32_t> objectsByName;
    for (const formats::SPlacement& placement : vecPlacements)
    {
        if (const std::string* pName = level.FindName(placement.uNameKey))
        {
            objectsByName.emplace(formats::ToLower(*pName), placement.uObjectId);
        }
    }

    std::unordered_map<std::uint32_t, std::uint32_t> templates;
    for (const formats::SPlacement& placement : vecPlacements)
    {
        // 0 means no property set.
        const std::string* pMesh = placement.uPropertySet != 0
                                       ? formats::FindMemberAs<std::string>(table, placement.uPropertySet, "Mesh")
                                       : nullptr;
        if (pMesh == nullptr)
        {
            continue;
        }
        const auto it = objectsByName.find(formats::ToLower(*pMesh));
        if (it != objectsByName.end() && it->second != placement.uObjectId)
        {
            templates.emplace(placement.uObjectId, it->second);
        }
    }
    return templates;
}

std::optional<SRegionWithTable> ReadRegionWithTable(const formats::CContainer& level, std::string& strError)
{
    SRegionWithTable result;
    const formats::SContainerEntry* pRegion = FindRegion(level);
    if (pRegion == nullptr)
    {
        strError = "the level file has no region";
        return std::nullopt;
    }
    auto region = formats::ParseRegion(level.GetData(*pRegion), strError);
    if (!region)
    {
        return std::nullopt;
    }
    const formats::SContainerEntry* pTable = FindBlock(level, region->uValueTableId, formats::EBlockType::VALUE_TABLE);
    if (pTable == nullptr)
    {
        strError = "the level file has no value table";
        return std::nullopt;
    }
    auto table = formats::ParseValueTable(level.GetData(*pTable), strError);
    if (!table)
    {
        return std::nullopt;
    }
    result.uRegionId = pRegion->uId;
    result.uValueTableId = region->uValueTableId;
    result.region = std::move(*region);
    result.table = std::move(*table);
    return result;
}

std::optional<SLevelStructure> ReadLevelStructure(const formats::CContainer& level, std::string& strError)
{
    auto regionWithTable = ReadRegionWithTable(level, strError);
    if (!regionWithTable)
    {
        return std::nullopt;
    }
    return BuildLevelStructure(level, std::move(*regionWithTable));
}

SLevelStructure BuildLevelStructure(const formats::CContainer& level, SRegionWithTable regionWithTable)
{
    SLevelStructure structure;
    structure.uRegionId = regionWithTable.uRegionId;
    structure.uValueTableId = regionWithTable.uValueTableId;
    structure.table = std::move(regionWithTable.table);
    const std::vector<formats::SPlacement>& vecPlacements = regionWithTable.region.vecPlacements;
    structure.modelTemplates = FindModelTemplates(level, vecPlacements, structure.table);
    structure.vecPlacements.reserve(vecPlacements.size());
    for (std::size_t uPlacement = 0; uPlacement < vecPlacements.size(); ++uPlacement)
    {
        SLevelPlacement& placement = structure.vecPlacements.emplace_back();
        placement.placement = vecPlacements[uPlacement];
        if (const std::string* pName = level.FindName(placement.placement.uNameKey))
        {
            placement.strName = *pName;
            placement.bNamed = true;
        }
        if (placement.placement.uPropertySet != 0)
        {
            if (const std::string* pClass =
                    formats::FindMemberAs<std::string>(structure.table, placement.placement.uPropertySet, "Class"))
            {
                placement.strClass = *pClass;
            }
        }
        const auto [found, bNew] =
            structure.objectsById.try_emplace(placement.placement.uObjectId, structure.vecObjects.size());
        if (bNew)
        {
            structure.vecObjects.push_back(ReadObjectLinks(level, placement.placement.uObjectId));
        }
        placement.uObject = found->second;
        structure.vecObjects[found->second].vecPlacements.push_back(uPlacement);
    }
    return structure;
}

} // namespace amber::toolkit
