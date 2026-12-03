/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_check.cpp
 * Purpose: Developer tool that reads a .scn file together with its .grf file and
 *          checks that the scene parser understands every block it can name. It
 *          only reads and prints, it never writes game data to disk.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/crc32.hpp"
#include "formats/region.hpp"
#include "formats/scene.hpp"
#include "formats/szdd.hpp"
#include "formats/value_table.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace amber
{

using formats::SContainerEntry;

static std::optional<formats::CContainer> LoadContainer(const std::filesystem::path& path, std::string& strError)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        strError = "cannot read " + path.string();
        return std::nullopt;
    }
    std::vector<std::uint8_t> vecData((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (formats::IsSzdd(vecData))
    {
        auto unpacked = formats::UnpackSzdd(vecData, strError);
        if (!unpacked)
        {
            return std::nullopt;
        }
        vecData = std::move(*unpacked);
    }
    return formats::CContainer::Parse(std::move(vecData), strError);
}

static std::uint32_t CrcOf(const std::string& strText)
{
    return formats::Crc32({reinterpret_cast<const std::uint8_t*>(strText.data()), strText.size()});
}

// What the value table says about one placement.
struct SPlacementInfo
{
    std::string strClass;
    bool bFireExpression = false;
    bool bActionTail = false;
};

static const formats::SValue* Member(const formats::SValueTable& table, std::uint32_t uGroup,
                                     const std::string& strName)
{
    return formats::FindMember(table, uGroup, strName);
}

// True if this group or one of its Action groups has an ActionType of 22 or 28.
static bool HasActionTail(const formats::SValueTable& table, std::uint32_t uGroup)
{
    if (const formats::SValue* pType = Member(table, uGroup, "ActionType"))
    {
        if (const auto* pInt = std::get_if<std::int32_t>(&pType->content);
            pInt != nullptr && (*pInt == 22 || *pInt == 28))
        {
            return true;
        }
    }
    const auto* pGroup = std::get_if<formats::ValueGroup>(&table.vecValues[uGroup].content);
    if (pGroup == nullptr)
    {
        return false;
    }
    for (const std::uint32_t uMember : *pGroup)
    {
        const formats::SValue& value = table.vecValues[uMember];
        const std::string& strName = table.vecStrings[value.uName].strText;
        const bool bAction = strName.size() > 6 && strName.compare(0, 6, "Action") == 0 &&
                             std::get_if<formats::ValueGroup>(&value.content) != nullptr;
        if (bAction && HasActionTail(table, uMember))
        {
            return true;
        }
    }
    return false;
}

static int Check(const std::filesystem::path& scnPath)
{
    std::string strError;
    const auto container = LoadContainer(scnPath, strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", scnPath.string().c_str(), strError.c_str());
        return 1;
    }
    const auto scene = formats::ParseScene(*container, strError);
    if (!scene)
    {
        std::fprintf(stderr, "%s: %s\n", scnPath.string().c_str(), strError.c_str());
        return 1;
    }
    std::printf("%s: version %u, level '%s'\n", scnPath.string().c_str(), scene->header.uVersion,
                scene->header.strLevelPath.c_str());
    std::printf("  trees: %zu + %zu + %zu nodes, %zu partitions, %zu blocks, %zu animals, camera %s, terrain %s\n",
                scene->vecHierarchy.size(), scene->vecTriggerHierarchy.size(), scene->vecTerrainHierarchy.size(),
                scene->vecPartitions.size(), scene->vecBlocks.size(), scene->vecAnimalNames.size(),
                scene->camera ? "yes" : "no", scene->terrain ? "yes" : "no");

    // The level file lies next to the scene file.
    const std::filesystem::path grfPath =
        scnPath.parent_path() / std::filesystem::path(scene->header.strLevelPath).filename();
    const auto grf = LoadContainer(grfPath, strError);
    if (!grf)
    {
        std::printf("  level file: %s\n", strError.c_str());
        return 0;
    }
    std::optional<formats::SRegion> region;
    std::optional<formats::SValueTable> table;
    for (const SContainerEntry& entry : grf->GetEntries())
    {
        if (entry.uType == static_cast<std::uint32_t>(formats::EBlockType::REGION))
        {
            region = formats::ParseRegion(grf->GetData(entry), strError);
        }
    }
    if (!region)
    {
        std::printf("  level file has no readable region: %s\n", strError.c_str());
        return 1;
    }
    if (const SContainerEntry* pTable = grf->FindById(region->uValueTableId))
    {
        table = formats::ParseValueTable(grf->GetData(*pTable), strError);
    }
    if (!table)
    {
        std::printf("  level file has no readable value table: %s\n", strError.c_str());
        return 1;
    }

    std::unordered_map<std::uint32_t, SPlacementInfo> placements;
    std::unordered_set<std::uint32_t> leafIds;
    for (const formats::SPlacement& placement : region->vecPlacements)
    {
        const std::string* pName = grf->FindName(placement.uNameKey);
        if (pName == nullptr)
        {
            continue;
        }
        const std::uint32_t uCrc = CrcOf(*pName);
        leafIds.insert(uCrc);
        SPlacementInfo info;
        if (placement.uPropertySet != 0)
        {
            if (const formats::SValue* pClass = Member(*table, placement.uPropertySet, "Class"))
            {
                if (const auto* pText = std::get_if<std::string>(&pClass->content))
                {
                    info.strClass = *pText;
                }
            }
            info.bFireExpression = Member(*table, placement.uPropertySet, "FireExpression") != nullptr;
            info.bActionTail = HasActionTail(*table, placement.uPropertySet);
        }
        placements.emplace(uCrc, std::move(info));
    }
    for (const formats::SSceneBlock& block : scene->vecBlocks)
    {
        leafIds.insert(block.uNumber);
    }

    std::string strGroupError;
    const auto groups = formats::FindGroups(*scene, leafIds, strGroupError);
    std::printf("  groups: %s\n", groups ? std::to_string(groups->size()).c_str() : strGroupError.c_str());

    std::map<std::string, std::pair<std::size_t, std::size_t>> counts; // kind -> read, failed
    std::map<std::string, std::string> firstError;
    const std::uint32_t uPlayer = CrcOf("Player");
    for (const formats::SSceneBlock& block : scene->vecBlocks)
    {
        const SContainerEntry* pEntry = container->FindById(block.uEntryId);
        const auto data = container->GetData(*pEntry);
        std::string strKind;
        bool bOk = false;
        std::string strBlockError;
        const std::uint32_t uVersion = scene->header.uVersion;
        const auto it = placements.find(block.uNumber);
        if (block.uNumber == uPlayer)
        {
            strKind = "player";
            bOk = formats::ParseCreatureBlock(data, uVersion, strBlockError).has_value();
        }
        else if (it == placements.end())
        {
            strKind = "no placement";
            // Parts of animals are transforms. Other blocks are not understood.
            bOk = formats::ParseTransformBlock(data, uVersion, strBlockError).has_value();
            if (!bOk && block.uNumber != formats::CAMERA_BLOCK_NUMBER)
            {
                strKind = "no placement, not a transform";
                bOk = true;
            }
            if (block.uNumber == formats::CAMERA_BLOCK_NUMBER)
            {
                strKind = "camera";
                bOk = formats::ParseCameraBlock(data, strBlockError).has_value();
            }
        }
        else if (const auto layout = formats::TriggerLayoutForClass(it->second.strClass, it->second.bFireExpression,
                                                                    it->second.bActionTail))
        {
            strKind = "trigger " + it->second.strClass;
            bOk = formats::ParseTriggerBlock(data, *layout, strBlockError).has_value();
        }
        else if (it->second.strClass == "CGun")
        {
            strKind = "gun";
            bOk = formats::ParseGunBlock(data, uVersion, strBlockError).has_value();
        }
        else if (it->second.strClass == "CAnimal")
        {
            strKind = "animal";
            bOk = formats::ParseCreatureBlock(data, uVersion, strBlockError).has_value();
        }
        else if (it->second.strClass == "CEntityAttached")
        {
            strKind = "attached";
            bOk = formats::ParseAttachedBlock(data, uVersion, strBlockError).has_value();
        }
        else if (data.size() == formats::TransformSize(uVersion))
        {
            strKind = "transform";
            bOk = formats::ParseTransformBlock(data, uVersion, strBlockError).has_value();
        }
        else
        {
            strKind = "other class " + it->second.strClass + " (not understood)";
            bOk = true;
        }
        auto& count = counts[strKind];
        ++(bOk ? count.first : count.second);
        if (!bOk && firstError.find(strKind) == firstError.end())
        {
            firstError[strKind] = strBlockError;
        }
    }
    for (const auto& [strKind, count] : counts)
    {
        std::printf("  %-52s %6zu read, %zu failed%s%s\n", strKind.c_str(), count.first, count.second,
                    count.second != 0 ? ": " : "", count.second != 0 ? firstError[strKind].c_str() : "");
    }
    return 0;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    if (iArgumentCount < 2)
    {
        std::fprintf(stderr, "Usage: amber_scene_check <file.scn>...\n");
        return 2;
    }
    int iResult = 0;
    for (int i = 1; i < iArgumentCount; ++i)
    {
        try
        {
            iResult |= amber::Check(pArguments[i]);
        }
        catch (const std::exception& error)
        {
            std::fprintf(stderr, "%s: %s\n", pArguments[i], error.what());
            iResult = 1;
        }
    }
    return iResult;
}
