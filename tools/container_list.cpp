/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    container_list.cpp
 * Purpose: Developer tool that shows the content of .scn and .grf files. It only
 *          reads and prints, it never writes game data to disk.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/material.hpp"
#include "formats/region.hpp"
#include "formats/szdd.hpp"
#include "formats/triangle_model.hpp"
#include "formats/value_table.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace amber
{

// Reads the value table and checks that the placements name groups in it.
static void ListValueTable(std::span<const std::uint8_t> data, const formats::SRegion& region)
{
    std::string strError;
    const auto table = formats::ParseValueTable(data, strError);
    if (!table)
    {
        std::printf("  value table: damaged, %s\n", strError.c_str());
        return;
    }
    // Values that are part of a group cannot be the property set of a placement.
    std::vector<bool> vecIsMember(table->vecValues.size());
    for (const formats::SValue& value : table->vecValues)
    {
        if (const auto* pGroup = std::get_if<formats::ValueGroup>(&value.content))
        {
            for (const std::uint32_t uMember : *pGroup)
            {
                vecIsMember[uMember] = true;
            }
        }
    }
    std::size_t uBadSets = 0;
    std::size_t uWithClass = 0;
    std::size_t uWithDiffuse = 0;
    for (const formats::SPlacement& placement : region.vecPlacements)
    {
        const std::uint32_t uSet = placement.uPropertySet;
        if (uSet == 0)
        {
            continue;
        }
        if (uSet >= table->vecValues.size() || vecIsMember[uSet] ||
            !std::holds_alternative<formats::ValueGroup>(table->vecValues[uSet].content))
        {
            ++uBadSets;
            continue;
        }
        uWithClass += formats::FindMember(*table, uSet, "Class") != nullptr ? 1 : 0;
        uWithDiffuse += formats::FindMember(*table, uSet, "Diffuse") != nullptr ? 1 : 0;
    }
    std::printf("  value table: %zu strings, %zu values, %zu bad property sets, %zu with class, %zu with Diffuse\n",
                table->vecStrings.size(), table->vecValues.size(), uBadSets, uWithClass, uWithDiffuse);
}

static int ListContainer(const char* szPath, bool bShowEntries)
{
    std::ifstream file(std::filesystem::path(szPath), std::ios::binary);
    std::vector<std::uint8_t> vecData;
    if (file)
    {
        vecData.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }
    if (!file && !file.eof())
    {
        std::fprintf(stderr, "Cannot read '%s'\n", szPath);
        return 1;
    }

    std::string strError;
    const bool bPacked = formats::IsSzdd(vecData);
    if (bPacked)
    {
        auto unpacked = formats::UnpackSzdd(vecData, strError);
        if (!unpacked)
        {
            std::fprintf(stderr, "%s: %s\n", szPath, strError.c_str());
            return 1;
        }
        vecData = std::move(*unpacked);
    }

    const std::size_t uUnpackedSize = vecData.size();
    const auto container = formats::CContainer::Parse(std::move(vecData), strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", szPath, strError.c_str());
        return 1;
    }

    std::unordered_set<std::uint32_t> keys;
    std::size_t uUnnamed = 0;
    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        keys.insert(entry.uKey);
        uUnnamed += container->FindName(entry.uKey) == nullptr ? 1 : 0;
    }
    std::printf("%s: %zu bytes%s, %zu entries, %zu keys, %zu names, %zu entries without name\n", szPath, uUnpackedSize,
                bPacked ? " (unpacked)" : "", container->GetEntries().size(), keys.size(), container->GetNames().size(),
                uUnnamed);

    std::size_t uPolygonModels = 0;
    std::size_t uTriangleModels = 0;
    std::size_t uOtherGeometry = 0;
    std::size_t uMappings = 0;
    std::size_t uBadMappings = 0;
    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType == static_cast<std::uint32_t>(formats::EBlockType::MAPPING))
        {
            ++(formats::ParseMapping(container->GetData(entry), strError) ? uMappings : uBadMappings);
        }
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::GEOMETRY))
        {
            continue;
        }
        if (formats::ParseGeometry(container->GetData(entry), strError))
        {
            ++uPolygonModels;
        }
        else if (formats::ParseTriangleModel(container->GetData(entry), strError))
        {
            ++uTriangleModels;
        }
        else
        {
            ++uOtherGeometry;
        }
    }
    if (uPolygonModels + uTriangleModels + uOtherGeometry != 0)
    {
        std::printf("  geometry: %zu polygon models, %zu triangle models, %zu blocks not understood\n", uPolygonModels,
                    uTriangleModels, uOtherGeometry);
        std::printf("  mappings: %zu read, %zu damaged\n", uMappings, uBadMappings);
    }

    std::size_t uMaterials = 0;
    std::size_t uBadMaterials = 0;
    std::size_t uMissingNames = 0;
    std::unordered_set<std::string> textures;
    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::MATERIAL))
        {
            continue;
        }
        const auto material = formats::ParseMaterial(container->GetData(entry), strError);
        if (!material)
        {
            ++uBadMaterials;
            continue;
        }
        ++uMaterials;
        for (const formats::SMaterialSlot& slot : material->vecSlots)
        {
            for (const std::uint32_t uKey : slot.uTextureKeys)
            {
                const std::string* pName = container->FindName(uKey);
                if (pName == nullptr)
                {
                    ++uMissingNames;
                }
                else if (!pName->empty())
                {
                    textures.insert(*pName);
                }
            }
        }
    }
    if (uMaterials + uBadMaterials != 0)
    {
        std::printf("  materials: %zu read, %zu damaged, %zu texture names, %zu keys without name\n", uMaterials,
                    uBadMaterials, textures.size(), uMissingNames);
    }

    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::REGION))
        {
            continue;
        }
        const auto region = formats::ParseRegion(container->GetData(entry), strError);
        if (!region)
        {
            std::printf("  region: damaged, %s\n", strError.c_str());
            continue;
        }
        std::size_t uWithProperties = 0;
        std::size_t uBadReferences = 0;
        for (const formats::SPlacement& placement : region->vecPlacements)
        {
            uWithProperties += placement.uPropertySet != 0 ? 1 : 0;
            const formats::SContainerEntry* pObject = container->FindById(placement.uObjectId);
            const bool bObject =
                pObject != nullptr && pObject->uType == static_cast<std::uint32_t>(formats::EBlockType::OBJECT);
            uBadReferences += bObject && container->FindName(placement.uNameKey) != nullptr ? 0 : 1;
        }
        const formats::SContainerEntry* pValues = container->FindById(region->uValueTableId);
        const bool bValues =
            pValues != nullptr && pValues->uType == static_cast<std::uint32_t>(formats::EBlockType::VALUE_TABLE);
        std::printf("  region: %zu placements, %zu with properties, %zu bad references, value table %s\n",
                    region->vecPlacements.size(), uWithProperties, uBadReferences, bValues ? "found" : "missing");
        if (bValues)
        {
            ListValueTable(container->GetData(*pValues), *region);
        }
    }

    if (bShowEntries)
    {
        std::printf("%8s %8s %8s %10s %10s  %s\n", "id", "type", "key", "offset", "size", "name");
        for (const formats::SContainerEntry& entry : container->GetEntries())
        {
            const std::string* pName = container->FindName(entry.uKey);
            std::printf("%08x %08x %08x %10u %10u  %s\n", entry.uId, entry.uType, entry.uKey, entry.uOffset,
                        entry.uSize, pName != nullptr ? pName->c_str() : "?");
        }
    }
    return 0;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    const bool bShowEntries = iArgumentCount == 3 && std::strcmp(pArguments[2], "--entries") == 0;
    if (iArgumentCount != 2 && !bShowEntries)
    {
        std::fprintf(stderr, "Usage: amber_container_list <file.scn|file.grf> [--entries]\n");
        return 2;
    }
    try
    {
        return amber::ListContainer(pArguments[1], bShowEntries);
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "%s: %s\n", pArguments[1], error.what());
        return 1;
    }
}
