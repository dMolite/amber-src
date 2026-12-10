/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_blocks.cpp
 * Purpose: Names and kinds of the blocks of a scene file, see scene_blocks.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/scene_blocks.hpp"

#include "formats/crc32.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"

#include <array>
#include <utility>

namespace amber::toolkit
{

namespace
{

// Names of the blocks of the whole level, found by trying words with the CRC32.
constexpr std::string_view PLAYER_NAME = "Player";
constexpr std::string_view AI_SYSTEM_NAME = "AI System";
constexpr std::string_view TERRAIN_NAME = "Terrain";
constexpr std::array<std::string_view, 4> LEVEL_BLOCK_NAMES = {PLAYER_NAME, AI_SYSTEM_NAME, TERRAIN_NAME,
                                                               "Audio Daemon"};

// Properties whose text, a "+" and the placement name name a part.
constexpr std::array<std::string_view, 5> PART_PROPERTIES = {"Body", "Head", "Tail", "Hand", "Foot"};

const std::string* FindText(const formats::SValueTable& table, std::uint32_t uGroup, std::string_view strName)
{
    const formats::SValue* pValue = formats::FindMember(table, uGroup, strName);
    return pValue != nullptr ? std::get_if<std::string>(&pValue->content) : nullptr;
}

// True if this group or one of its Action groups has an ActionType of 22 or 28.
bool HasActionTail(const formats::SValueTable& table, std::uint32_t uGroup)
{
    if (const formats::SValue* pType = formats::FindMember(table, uGroup, "ActionType"))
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
        const bool bAction = strName.size() > 6 && strName.starts_with("Action") &&
                             std::holds_alternative<formats::ValueGroup>(value.content);
        if (bAction && HasActionTail(table, uMember))
        {
            return true;
        }
    }
    return false;
}

// The kind of a block of a placement of the class.
ESceneBlockKind KindOfClass(const SScenePlacement& placement, std::size_t uSize, std::uint32_t uVersion,
                            std::optional<formats::STriggerLayout>& triggerLayout)
{
    triggerLayout =
        formats::TriggerLayoutForClass(placement.strClass, placement.bFireExpression, placement.bActionTail);
    if (triggerLayout)
    {
        return ESceneBlockKind::TRIGGER;
    }
    if (placement.strClass == "CGun")
    {
        return ESceneBlockKind::GUN;
    }
    if (placement.strClass == "CAnimal")
    {
        return ESceneBlockKind::ANIMAL;
    }
    if (placement.strClass == "CEntityAttached")
    {
        return ESceneBlockKind::ATTACHED;
    }
    return uSize == formats::TransformSize(uVersion) ? ESceneBlockKind::TRANSFORM : ESceneBlockKind::OTHER;
}

} // namespace

std::optional<std::filesystem::path> FindSceneLevel(const std::filesystem::path& scenePath,
                                                    std::string_view strLevelPath, std::string& strError)
{
    const std::size_t uSeparator = strLevelPath.find_last_of("/\\");
    const std::string_view strFileName =
        uSeparator == std::string_view::npos ? strLevelPath : strLevelPath.substr(uSeparator + 1);
    auto path = FindFileIgnoringCase(FolderOf(scenePath), strFileName);
    if (!path)
    {
        strError = std::string("'").append(strFileName).append("' is not next to the scene file");
    }
    return path;
}

std::optional<SScenePlacements> ReadScenePlacements(const formats::CContainer& level, std::string& strError)
{
    std::optional<formats::SRegion> region;
    for (const formats::SContainerEntry& entry : level.GetEntries())
    {
        if (entry.uType == static_cast<std::uint32_t>(formats::EBlockType::REGION))
        {
            region = formats::ParseRegion(level.GetData(entry), strError);
            break;
        }
    }
    if (!region)
    {
        if (strError.empty())
        {
            strError = "the level file has no region";
        }
        return std::nullopt;
    }
    const formats::SContainerEntry* pTable = level.FindById(region->uValueTableId);
    if (pTable == nullptr)
    {
        strError = "the level file has no value table";
        return std::nullopt;
    }
    const auto table = formats::ParseValueTable(level.GetData(*pTable), strError);
    if (!table)
    {
        return std::nullopt;
    }
    return CollectScenePlacements(level, *region, *table);
}

SScenePlacements CollectScenePlacements(const formats::CContainer& level, const formats::SRegion& region,
                                        const formats::SValueTable& table)
{
    SScenePlacements result;
    for (const formats::SPlacement& placement : region.vecPlacements)
    {
        const std::string* pName = level.FindName(placement.uNameKey);
        if (pName == nullptr)
        {
            continue;
        }
        SScenePlacement info;
        info.strName = *pName;
        if (placement.uPropertySet != 0)
        {
            if (const std::string* pClass = FindText(table, placement.uPropertySet, "Class"))
            {
                info.strClass = *pClass;
            }
            info.bFireExpression = formats::FindMember(table, placement.uPropertySet, "FireExpression") != nullptr;
            info.bActionTail = HasActionTail(table, placement.uPropertySet);
            for (const std::string_view strProperty : PART_PROPERTIES)
            {
                if (const std::string* pPart = FindText(table, placement.uPropertySet, strProperty))
                {
                    std::string strPart = *pPart + "+" + *pName;
                    result.parts.emplace(formats::Crc32OfText(strPart), std::move(strPart));
                }
            }
        }
        result.placements.emplace(formats::Crc32OfText(*pName), std::move(info));
    }
    return result;
}

std::string_view SceneBlockKindName(ESceneBlockKind kind)
{
    switch (kind)
    {
        case ESceneBlockKind::TRANSFORM:
            return "transform";
        case ESceneBlockKind::PLAYER:
            return "player";
        case ESceneBlockKind::ANIMAL:
            return "animal";
        case ESceneBlockKind::GUN:
            return "gun";
        case ESceneBlockKind::ATTACHED:
            return "attached";
        case ESceneBlockKind::TRIGGER:
            return "trigger";
        case ESceneBlockKind::CAMERA:
            return "camera";
        case ESceneBlockKind::AI_SYSTEM:
            return "AI system";
        case ESceneBlockKind::TERRAIN:
            return "terrain";
        case ESceneBlockKind::OTHER:
            break;
    }
    return "not understood";
}

std::vector<SSceneBlockInfo> NameSceneBlocks(const formats::CContainer& container, const formats::SScene& scene,
                                             const SScenePlacements* pPlacements)
{
    std::unordered_map<std::uint32_t, std::string_view> levelNames;
    for (const std::string_view strName : LEVEL_BLOCK_NAMES)
    {
        levelNames.emplace(formats::Crc32OfText(strName), strName);
    }
    const std::uint32_t uVersion = scene.header.uVersion;

    std::vector<SSceneBlockInfo> vecInfos;
    vecInfos.reserve(scene.vecBlocks.size());
    for (const formats::SSceneBlock& block : scene.vecBlocks)
    {
        SSceneBlockInfo& info = vecInfos.emplace_back();
        info.block = block;
        const formats::SContainerEntry* pEntry = container.FindById(block.uEntryId);
        const std::size_t uSize = pEntry != nullptr ? pEntry->uSize : 0;
        const bool bTransformSize = uSize == formats::TransformSize(uVersion);
        info.kind = bTransformSize ? ESceneBlockKind::TRANSFORM : ESceneBlockKind::OTHER;

        if (const auto level = levelNames.find(block.uNumber); level != levelNames.end())
        {
            info.strName = level->second;
            info.nameSource = ESceneName::LEVEL;
            if (level->second == PLAYER_NAME)
            {
                info.kind = ESceneBlockKind::PLAYER;
            }
            else if (level->second == AI_SYSTEM_NAME)
            {
                info.kind = ESceneBlockKind::AI_SYSTEM;
            }
            else if (level->second == TERRAIN_NAME)
            {
                info.kind = ESceneBlockKind::TERRAIN;
            }
            else
            {
                info.kind = ESceneBlockKind::OTHER;
            }
            continue;
        }
        if (block.uNumber == formats::CAMERA_BLOCK_NUMBER)
        {
            info.kind = ESceneBlockKind::CAMERA;
            continue;
        }
        if (pPlacements == nullptr)
        {
            continue;
        }
        if (const auto placement = pPlacements->placements.find(block.uNumber);
            placement != pPlacements->placements.end())
        {
            info.strName = placement->second.strName;
            info.nameSource = ESceneName::PLACEMENT;
            info.strClass = placement->second.strClass;
            info.kind = KindOfClass(placement->second, uSize, uVersion, info.triggerLayout);
        }
        else if (const auto part = pPlacements->parts.find(block.uNumber); part != pPlacements->parts.end())
        {
            info.strName = part->second;
            info.nameSource = ESceneName::PART;
        }
    }
    return vecInfos;
}

std::unordered_set<std::uint32_t> SceneLeafIds(const formats::SScene& scene, const SScenePlacements& placements)
{
    std::unordered_set<std::uint32_t> leafIds;
    for (const auto& entry : placements.placements)
    {
        leafIds.insert(entry.first);
    }
    for (const formats::SSceneBlock& block : scene.vecBlocks)
    {
        leafIds.insert(block.uNumber);
    }
    return leafIds;
}

std::optional<SceneBlockContent> ParseSceneBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                 const SSceneBlockInfo& info, std::string& strError)
{
    const auto Wrap = [](auto parsed) -> std::optional<SceneBlockContent>
    {
        if (!parsed)
        {
            return std::nullopt;
        }
        return SceneBlockContent(std::move(*parsed));
    };
    switch (info.kind)
    {
        case ESceneBlockKind::TRANSFORM:
            return Wrap(formats::ParseTransformBlock(data, uVersion, strError));
        case ESceneBlockKind::PLAYER:
        case ESceneBlockKind::ANIMAL:
            return Wrap(formats::ParseCreatureBlock(data, uVersion, strError));
        case ESceneBlockKind::GUN:
            return Wrap(formats::ParseGunBlock(data, uVersion, strError));
        case ESceneBlockKind::ATTACHED:
            return Wrap(formats::ParseAttachedBlock(data, uVersion, strError));
        case ESceneBlockKind::TRIGGER:
            if (!info.triggerLayout)
            {
                strError = "the layout of the trigger is not known";
                return std::nullopt;
            }
            return Wrap(formats::ParseTriggerBlock(data, *info.triggerLayout, strError));
        case ESceneBlockKind::CAMERA:
            return Wrap(formats::ParseCameraBlock(data, strError));
        case ESceneBlockKind::AI_SYSTEM:
            return Wrap(formats::ParseAiSystem(data, strError));
        case ESceneBlockKind::TERRAIN:
            return Wrap(formats::ParseTerrainSettings(data, strError));
        case ESceneBlockKind::OTHER:
            break;
    }
    return SceneBlockContent();
}

const SSceneBlockInfo* SSceneIndex::FindByEntry(std::uint32_t uEntryId) const
{
    const auto found = byEntry.find(uEntryId);
    return found != byEntry.end() ? &vecBlocks[found->second] : nullptr;
}

const SSceneBlockInfo* SSceneIndex::FindByNumber(std::uint32_t uNumber) const
{
    const auto found = byNumber.find(uNumber);
    return found != byNumber.end() ? &vecBlocks[found->second] : nullptr;
}

std::string SSceneIndex::NameOf(std::uint32_t uNumber) const
{
    if (const SSceneBlockInfo* pBlock = FindByNumber(uNumber); pBlock != nullptr && !pBlock->strName.empty())
    {
        return pBlock->strName;
    }
    if (!placements)
    {
        return {};
    }
    if (const auto placement = placements->placements.find(uNumber); placement != placements->placements.end())
    {
        return placement->second.strName;
    }
    if (const auto part = placements->parts.find(uNumber); part != placements->parts.end())
    {
        return part->second;
    }
    return {};
}

std::optional<SSceneIndex> ReadSceneIndex(const formats::CContainer& container, const std::filesystem::path& scenePath,
                                          std::string& strError)
{
    auto scene = formats::ParseScene(container, strError);
    if (!scene)
    {
        return std::nullopt;
    }
    SSceneIndex index;
    index.scene = std::move(*scene);
    if (const auto levelPath = FindSceneLevel(scenePath, index.scene.header.strLevelPath, index.strLevelError))
    {
        index.strLevelPath = PathToUtf8(*levelPath);
        if (const auto level = OpenLevel(*levelPath, index.strLevelError))
        {
            index.placements = ReadScenePlacements(*level, index.strLevelError);
        }
    }
    index.vecBlocks = NameSceneBlocks(container, index.scene, index.placements ? &*index.placements : nullptr);
    for (std::size_t uBlock = 0; uBlock < index.vecBlocks.size(); ++uBlock)
    {
        index.byEntry.emplace(index.vecBlocks[uBlock].block.uEntryId, uBlock);
        index.byNumber.emplace(index.vecBlocks[uBlock].block.uNumber, uBlock);
    }
    if (index.placements)
    {
        std::string strGroupError;
        if (auto groups = formats::FindGroups(index.scene, SceneLeafIds(index.scene, *index.placements), strGroupError))
        {
            index.vecGroups = std::move(*groups);
        }
    }
    return index;
}

} // namespace amber::toolkit
