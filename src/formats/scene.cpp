/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene.cpp
 * Purpose: Parsing and validation of the blocks of scene files.
 * Source:  Format derived from our own analysis, see docs/formats/scene.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/scene.hpp"

#include "formats/binary_read.hpp"
#include "formats/crc32.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <unordered_map>

namespace amber::formats
{

namespace
{

constexpr std::size_t HEADER_SIZE = 1348;
constexpr std::size_t HEADER_PATH_OFFSET = 4;
constexpr std::size_t HEADER_PATH_SIZE = 1280;
constexpr std::size_t PARTITION_SIZE_NEW = 28;
constexpr std::size_t PARTITION_SIZE_OLD = 24;
constexpr std::size_t CREATURE_RECORD_SIZE = 48;
constexpr std::size_t EXPRESSION_SIZE = 64;
constexpr std::size_t TRIGGER_COMMON_SIZE = 28;
constexpr std::size_t CAMERA_SIZE = 124;
constexpr std::size_t TERRAIN_SIZE = 72;
constexpr std::size_t AI_SYSTEM_HEADER = 64;
constexpr std::size_t AI_SYSTEM_COUNT_OFFSET = 60;

struct SFailure
{
    std::string& strError;

    std::nullopt_t operator()(const char* szReason) const
    {
        strError = szReason;
        return std::nullopt;
    }
};

SVector3 ReadVector(std::span<const std::uint8_t> data, std::size_t uOffset)
{
    return {ReadF32(data, uOffset), ReadF32(data, uOffset + 4), ReadF32(data, uOffset + 8)};
}

SQuaternion ReadQuaternion(std::span<const std::uint8_t> data, std::size_t uOffset)
{
    return {ReadF32(data, uOffset), ReadF32(data, uOffset + 4), ReadF32(data, uOffset + 8),
            ReadF32(data, uOffset + 12)};
}

bool IsFinite(const SVector3& vector)
{
    return std::isfinite(vector.flX) && std::isfinite(vector.flY) && std::isfinite(vector.flZ);
}

bool IsFinite(const SQuaternion& q)
{
    return std::isfinite(q.flW) && std::isfinite(q.flX) && std::isfinite(q.flY) && std::isfinite(q.flZ);
}

bool IsKnownVersion(std::uint32_t uVersion)
{
    return uVersion == SCENE_VERSION_NEW || uVersion == SCENE_VERSION_OLD;
}

bool EqualsIgnoreCase(std::string_view strA, std::string_view strB)
{
    return strA.size() == strB.size() && std::equal(strA.begin(), strA.end(), strB.begin(),
                                                    [](char a, char b)
                                                    {
                                                        return std::tolower(static_cast<unsigned char>(a)) ==
                                                               std::tolower(static_cast<unsigned char>(b));
                                                    });
}

// Parses 1 to 8 hexadecimal digits.
std::optional<std::uint32_t> ParseHexNumber(std::string_view strText)
{
    if (strText.empty() || strText.size() > 8)
    {
        return std::nullopt;
    }
    std::uint32_t uValue = 0;
    for (const char c : strText)
    {
        std::uint32_t uDigit = 0;
        if (c >= '0' && c <= '9')
        {
            uDigit = static_cast<std::uint32_t>(c - '0');
        }
        else if (c >= 'a' && c <= 'f')
        {
            uDigit = static_cast<std::uint32_t>(c - 'a') + 10;
        }
        else if (c >= 'A' && c <= 'F')
        {
            uDigit = static_cast<std::uint32_t>(c - 'A') + 10;
        }
        else
        {
            return std::nullopt;
        }
        uValue = uValue << 4U | uDigit;
    }
    return uValue;
}

std::uint32_t Crc32OfText(std::string_view strText)
{
    return Crc32({reinterpret_cast<const std::uint8_t*>(strText.data()), strText.size()});
}

// The slots are those found in the tail of the animals, see scene.md.
constexpr std::array<SAnimalActionSlot, 23> ANIMAL_ACTION_SLOTS = {{
    {128, "ActNothing ActEat"},
    {144, "ActBite"},
    {176, "ActRam"},
    {192, "ActDrink"},
    {256, "ActOuch"},
    {288, "ActHowl"},
    {304, "ActDie ActSnarl"},
    {320, "ActCroon"},
    {336, "ActDie ActSnarl"},
    {352, "ActMoveToward"},
    {416, "ActWander"},
    {468, "ActStayNear"},
    {504, "ActFlee"},
    {520, "ActPursue"},
    {552, "ActGetOut"},
    {568, "ActApproach"},
    {600, "ActMoveBy"},
    {648, "ActSniffTarget"},
    {680, "ActRearBack"},
    {712, "ActCower"},
    {728, "ActGlare"},
    {760, "ActLookAround"},
    {776, "ActNothing ActEat"},
}};

} // namespace

std::span<const SAnimalActionSlot> AnimalActionSlots()
{
    return ANIMAL_ACTION_SLOTS;
}

std::optional<STriggerLayout> TriggerLayoutForClass(std::string_view strClass, bool bFireExpression, bool bActionTail)
{
    constexpr std::string_view SUFFIX = "Trigger";
    if (strClass.size() < SUFFIX.size() || strClass.substr(strClass.size() - SUFFIX.size()) != SUFFIX)
    {
        return std::nullopt;
    }
    STriggerLayout layout{};
    layout.bFireExpression = bFireExpression;
    layout.bActionTail = bActionTail;
    if (strClass == "CLocationTrigger")
    {
        layout.uClassSize = 72;
    }
    else if (strClass == "CTimerTrigger")
    {
        layout.uClassSize = 8;
    }
    else if (strClass == "CStartTrigger")
    {
        layout.uClassSize = 4;
    }
    else if (strClass == "CSequenceTrigger")
    {
        layout.bSequenceWord = true;
    }
    return layout;
}

std::optional<SSceneHeader> ParseSceneHeader(std::span<const std::uint8_t> data, std::string& strError)
{
    const SFailure Fail{strError};
    if (data.size() != HEADER_SIZE)
    {
        return Fail("scene header has the wrong size");
    }
    SSceneHeader header;
    header.uVersion = ReadU32(data, 0);
    if (!IsKnownVersion(header.uVersion))
    {
        return Fail("scene version is not known");
    }
    const auto path = data.subspan(HEADER_PATH_OFFSET, HEADER_PATH_SIZE);
    const auto end = std::find(path.begin(), path.end(), std::uint8_t{0});
    if (end == path.end())
    {
        return Fail("scene header path is not terminated");
    }
    header.strLevelPath.assign(path.begin(), end);
    return header;
}

std::optional<std::vector<SHierarchyNode>> ParseHierarchy(std::span<const std::uint8_t> data, std::string& strError)
{
    const SFailure Fail{strError};
    if (data.size() % 8 != 0)
    {
        return Fail("hierarchy size is not a multiple of 8");
    }
    std::vector<SHierarchyNode> vecNodes;
    vecNodes.reserve(data.size() / 8);
    std::unordered_set<std::uint32_t> ids;
    for (std::size_t uPos = 0; uPos < data.size(); uPos += 8)
    {
        const SHierarchyNode node{ReadU32(data, uPos), ReadU32(data, uPos + 4)};
        if (!ids.insert(node.uNodeId).second)
        {
            return Fail("hierarchy has a node ID twice");
        }
        vecNodes.push_back(node);
    }
    for (const SHierarchyNode& node : vecNodes)
    {
        if (node.uParentId != 0 && !ids.contains(node.uParentId))
        {
            return Fail("hierarchy node has an unknown parent");
        }
    }
    return vecNodes;
}

std::optional<std::vector<SPartition>> ParsePartitions(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                       std::string& strError)
{
    const SFailure Fail{strError};
    if (!IsKnownVersion(uVersion))
    {
        return Fail("scene version is not known");
    }
    const bool bFlags = uVersion == SCENE_VERSION_NEW;
    const std::size_t uRecordSize = bFlags ? PARTITION_SIZE_NEW : PARTITION_SIZE_OLD;
    if (data.empty() || data[0] != 1 || (data.size() - 1) % uRecordSize != 0)
    {
        return Fail("partitions block does not fit its records");
    }
    std::vector<SPartition> vecPartitions;
    vecPartitions.reserve((data.size() - 1) / uRecordSize);
    for (std::size_t uPos = 1; uPos < data.size(); uPos += uRecordSize)
    {
        SPartition partition{};
        std::size_t uAt = uPos;
        if (bFlags)
        {
            partition.uFlags = ReadU32(data, uAt);
            uAt += 4;
        }
        partition.centre = ReadVector(data, uAt);
        partition.halfSize = ReadVector(data, uAt + 12);
        if (!IsFinite(partition.centre) || !IsFinite(partition.halfSize) || partition.halfSize.flX < 0.0F ||
            partition.halfSize.flY < 0.0F || partition.halfSize.flZ < 0.0F)
        {
            return Fail("partition has an invalid box");
        }
        vecPartitions.push_back(partition);
    }
    return vecPartitions;
}

std::optional<STransform> ParseTransform(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                         std::string& strError)
{
    const SFailure Fail{strError};
    if (!IsKnownVersion(uVersion))
    {
        return Fail("scene version is not known");
    }
    if (data.size() < TransformSize(uVersion))
    {
        return Fail("block is too small for a transform");
    }
    STransform transform{};
    transform.position = ReadVector(data, 0);
    transform.rotation = ReadQuaternion(data, 12);
    transform.flScale = ReadF32(data, 28);
    transform.uFlags = uVersion == SCENE_VERSION_NEW ? ReadU32(data, 32) : 0;
    if (!IsFinite(transform.position) || !IsFinite(transform.rotation) || !std::isfinite(transform.flScale))
    {
        return Fail("transform has an invalid value");
    }
    return transform;
}

std::optional<STransform> ParseTransformBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                              std::string& strError)
{
    if (IsKnownVersion(uVersion) && data.size() != TransformSize(uVersion))
    {
        strError = "block does not have the size of a transform";
        return std::nullopt;
    }
    return ParseTransform(data, uVersion, strError);
}

std::optional<SGunBlock> ParseGunBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                       std::string& strError)
{
    const SFailure Fail{strError};
    if (!IsKnownVersion(uVersion))
    {
        return Fail("scene version is not known");
    }
    const std::size_t uTransform = TransformSize(uVersion);
    if (data.size() != uTransform + 8)
    {
        return Fail("gun block has the wrong size");
    }
    const auto transform = ParseTransform(data, uVersion, strError);
    if (!transform)
    {
        return std::nullopt;
    }
    if (ReadU32(data, uTransform + 4) != 0)
    {
        return Fail("gun block does not end in 0");
    }
    return SGunBlock{*transform, ReadU32(data, uTransform)};
}

std::optional<SAttachedBlock> ParseAttachedBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                 std::string& strError)
{
    const SFailure Fail{strError};
    if (!IsKnownVersion(uVersion))
    {
        return Fail("scene version is not known");
    }
    // This block has no flags value, so that its transform has 32 bytes.
    if (data.size() != 64)
    {
        return Fail("attached block has the wrong size");
    }
    const auto transform = ParseTransform(data.first(32), SCENE_VERSION_OLD, strError);
    if (!transform)
    {
        return std::nullopt;
    }
    SAttachedBlock block{};
    block.transform = *transform;
    block.offset = ReadVector(data, 32);
    block.offsetRotation = ReadQuaternion(data, 44);
    block.uTargetName = ReadU32(data, 60);
    if (!IsFinite(block.offset) || !IsFinite(block.offsetRotation))
    {
        return Fail("attached block has an invalid value");
    }
    return block;
}

std::optional<SCreatureBlock> ParseCreatureBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                 std::string& strError)
{
    const SFailure Fail{strError};
    if (!IsKnownVersion(uVersion))
    {
        return Fail("scene version is not known");
    }
    const std::size_t uTransform = TransformSize(uVersion);
    // Nine floats in version 22, eight in version 16, so that the count of the
    // records lies at 72 or 64.
    const std::size_t uCountOffset = uVersion == SCENE_VERSION_NEW ? 72 : 64;
    if (data.size() < uCountOffset + 4)
    {
        return Fail("creature block is too small");
    }
    const auto transform = ParseTransform(data, uVersion, strError);
    if (!transform)
    {
        return std::nullopt;
    }
    const std::uint32_t uCount = ReadU32(data, uCountOffset);
    const std::uint64_t uRecordsEnd = std::uint64_t{uCountOffset} + 4 + std::uint64_t{uCount} * CREATURE_RECORD_SIZE;
    if (uRecordsEnd > data.size())
    {
        return Fail("creature block is too small for its records");
    }

    SCreatureBlock block{};
    block.transform = *transform;
    for (std::size_t uPos = uTransform; uPos < uCountOffset; uPos += 4)
    {
        block.vecHead.push_back(ReadF32(data, uPos));
    }
    block.vecRecords.reserve(uCount);
    std::size_t uPos = uCountOffset + 4;
    for (std::uint32_t i = 0; i < uCount; ++i, uPos += CREATURE_RECORD_SIZE)
    {
        SCreatureRecord record{};
        for (std::size_t j = 0; j < 9; ++j)
        {
            record.matrix[j] = ReadF32(data, uPos + 4 * j);
        }
        for (std::size_t j = 0; j < 3; ++j)
        {
            record.flPosition[j] = ReadF32(data, uPos + 36 + 4 * j);
        }
        for (const float flValue : record.matrix)
        {
            if (!std::isfinite(flValue))
            {
                return Fail("creature record has an invalid value");
            }
        }
        block.vecRecords.push_back(record);
    }
    block.vecTail.assign(data.begin() + static_cast<std::ptrdiff_t>(uRecordsEnd), data.end());
    return block;
}

std::optional<STriggerBlock> ParseTriggerBlock(std::span<const std::uint8_t> data, const STriggerLayout& layout,
                                               std::string& strError)
{
    const SFailure Fail{strError};
    const std::size_t uExpression = layout.bFireExpression ? EXPRESSION_SIZE : 0;
    const std::size_t uSequence = layout.bSequenceWord ? 4 : 0;
    const std::size_t uTail = layout.bActionTail ? 4 : 0;
    const std::size_t uExpected = uExpression + uSequence + TRIGGER_COMMON_SIZE + layout.uClassSize + uTail;
    if (data.size() != uExpected)
    {
        return Fail("trigger block does not have the size of its layout");
    }

    STriggerBlock block{};
    std::size_t uPos = 0;
    if (layout.bFireExpression)
    {
        block.bHasExpression = true;
        for (std::size_t i = 0; i < block.expression.size(); ++i)
        {
            block.expression[i] = ReadU32(data, 4 * i);
        }
        uPos += EXPRESSION_SIZE;
    }
    if (layout.bSequenceWord)
    {
        block.uSequenceWord = ReadU32(data, uPos);
        uPos += 4;
    }
    block.uUnknown0 = ReadU32(data, uPos);
    block.iFireCount = static_cast<std::int32_t>(ReadU32(data, uPos + 4));
    block.iMinusOne = static_cast<std::int32_t>(ReadU32(data, uPos + 8));
    block.flMinusOne = ReadF32(data, uPos + 12);
    for (std::size_t i = 0; i < 3; ++i)
    {
        block.uLastWords[i] = ReadU32(data, uPos + 16 + 4 * i);
    }
    uPos += TRIGGER_COMMON_SIZE;
    block.vecClassData.assign(data.begin() + static_cast<std::ptrdiff_t>(uPos),
                              data.begin() + static_cast<std::ptrdiff_t>(uPos + layout.uClassSize));
    uPos += layout.uClassSize;
    if (layout.bActionTail)
    {
        block.uActionTail = ReadU32(data, uPos);
    }
    return block;
}

std::optional<SCameraBlock> ParseCameraBlock(std::span<const std::uint8_t> data, std::string& strError)
{
    const SFailure Fail{strError};
    if (data.size() != CAMERA_SIZE)
    {
        return Fail("camera block has the wrong size");
    }
    SCameraBlock camera{};
    for (std::size_t i = 0; i < camera.flRaw.size(); ++i)
    {
        camera.flRaw[i] = ReadF32(data, 4 * i);
        if (!std::isfinite(camera.flRaw[i]))
        {
            return Fail("camera block has an invalid value");
        }
    }
    camera.position = ReadVector(data, 0);
    camera.rotation = ReadQuaternion(data, 12);
    camera.flWindowWidth = camera.flRaw[9];
    camera.flWindowHeight = camera.flRaw[10];
    camera.flNear = camera.flRaw[23];
    camera.flFar = camera.flRaw[24];
    camera.flTanHalfAngle = camera.flRaw[27];
    camera.flAspect = camera.flRaw[28];
    camera.flFocalLength = camera.flRaw[30];
    return camera;
}

std::optional<std::vector<std::uint32_t>> ParseAiSystem(std::span<const std::uint8_t> data, std::string& strError)
{
    const SFailure Fail{strError};
    if (data.size() < AI_SYSTEM_HEADER)
    {
        return Fail("AI system block is too small");
    }
    const std::uint32_t uCount = ReadU32(data, AI_SYSTEM_COUNT_OFFSET);
    if (AI_SYSTEM_HEADER + std::uint64_t{uCount} * 4 != data.size())
    {
        return Fail("AI system size does not match its count");
    }
    std::vector<std::uint32_t> vecNames(uCount);
    for (std::uint32_t i = 0; i < uCount; ++i)
    {
        vecNames[i] = ReadU32(data, AI_SYSTEM_HEADER + 4ULL * i);
    }
    return vecNames;
}

std::optional<STerrainSettings> ParseTerrainSettings(std::span<const std::uint8_t> data, std::string& strError)
{
    const SFailure Fail{strError};
    if (data.size() != TERRAIN_SIZE)
    {
        return Fail("terrain settings have the wrong size");
    }
    STerrainSettings settings{};
    for (std::size_t i = 0; i < settings.uRaw.size(); ++i)
    {
        settings.uRaw[i] = ReadU32(data, 4 * i);
    }
    settings.flPixelTolerance = ReadF32(data, 4);
    settings.flPixelToleranceFar = ReadF32(data, 8);
    settings.flNoTextureDistance = ReadF32(data, 40);
    settings.flNoDynamicTextureDistance = ReadF32(data, 44);
    return settings;
}

std::optional<SScene> ParseScene(const CContainer& container, std::string& strError)
{
    const SFailure Fail{strError};

    // Named blocks, and the blocks with a number as name.
    const SContainerEntry* pHeader = nullptr;
    const SContainerEntry* pPartitions = nullptr;
    const SContainerEntry* pHierarchy = nullptr;
    const SContainerEntry* pTerrainHierarchy = nullptr;
    const SContainerEntry* pTriggerHierarchy = nullptr;
    std::unordered_map<std::uint32_t, const SContainerEntry*> byNumber;
    SScene scene{};
    for (const SContainerEntry& entry : container.GetEntries())
    {
        const std::string* pName = container.FindName(entry.uKey);
        if (pName == nullptr)
        {
            return Fail("scene block has no name");
        }
        if (EqualsIgnoreCase(*pName, "Header"))
        {
            pHeader = &entry;
        }
        else if (EqualsIgnoreCase(*pName, "Partitions"))
        {
            pPartitions = &entry;
        }
        else if (EqualsIgnoreCase(*pName, "Hierarchy"))
        {
            pHierarchy = &entry;
        }
        else if (EqualsIgnoreCase(*pName, "TerrainHierarchy"))
        {
            pTerrainHierarchy = &entry;
        }
        else if (EqualsIgnoreCase(*pName, "TriggerHierarchy"))
        {
            pTriggerHierarchy = &entry;
        }
        else if (const auto uNumber = ParseHexNumber(*pName))
        {
            if (!byNumber.emplace(*uNumber, &entry).second)
            {
                return Fail("scene has a block number twice");
            }
            scene.vecBlocks.push_back({*uNumber, entry.uId});
        }
        else
        {
            return Fail("scene has a block with an unknown name");
        }
    }
    if (pHeader == nullptr || pPartitions == nullptr || pHierarchy == nullptr || pTerrainHierarchy == nullptr ||
        pTriggerHierarchy == nullptr)
    {
        return Fail("scene lacks one of its five named blocks");
    }

    auto header = ParseSceneHeader(container.GetData(*pHeader), strError);
    if (!header)
    {
        return std::nullopt;
    }
    scene.header = std::move(*header);

    const auto ReadTree = [&](const SContainerEntry& entry, std::vector<SHierarchyNode>& vecOut)
    {
        auto nodes = ParseHierarchy(container.GetData(entry), strError);
        if (!nodes)
        {
            return false;
        }
        vecOut = std::move(*nodes);
        return true;
    };
    if (!ReadTree(*pHierarchy, scene.vecHierarchy) || !ReadTree(*pTriggerHierarchy, scene.vecTriggerHierarchy) ||
        !ReadTree(*pTerrainHierarchy, scene.vecTerrainHierarchy))
    {
        return std::nullopt;
    }

    auto partitions = ParsePartitions(container.GetData(*pPartitions), scene.header.uVersion, strError);
    if (!partitions)
    {
        return std::nullopt;
    }
    scene.vecPartitions = std::move(*partitions);

    if (const auto it = byNumber.find(CAMERA_BLOCK_NUMBER); it != byNumber.end())
    {
        scene.camera = ParseCameraBlock(container.GetData(*it->second), strError);
        if (!scene.camera)
        {
            return std::nullopt;
        }
    }
    if (const auto it = byNumber.find(Crc32OfText("AI System")); it != byNumber.end())
    {
        auto names = ParseAiSystem(container.GetData(*it->second), strError);
        if (!names)
        {
            return std::nullopt;
        }
        scene.vecAnimalNames = std::move(*names);
    }
    if (const auto it = byNumber.find(Crc32OfText("Terrain")); it != byNumber.end())
    {
        scene.terrain = ParseTerrainSettings(container.GetData(*it->second), strError);
        if (!scene.terrain)
        {
            return std::nullopt;
        }
    }
    return scene;
}

std::optional<std::vector<SSceneGroup>> FindGroups(const SScene& scene,
                                                   const std::unordered_set<std::uint32_t>& leafIds,
                                                   std::string& strError)
{
    struct STreeRef
    {
        ETree tree;
        const std::vector<SHierarchyNode>& vecNodes;
    };
    const std::array<STreeRef, 3> trees = {{{ETree::HIERARCHY, scene.vecHierarchy},
                                            {ETree::TRIGGER, scene.vecTriggerHierarchy},
                                            {ETree::TERRAIN, scene.vecTerrainHierarchy}}};
    std::vector<SSceneGroup> vecGroups;
    for (const STreeRef& tree : trees)
    {
        std::unordered_set<std::uint32_t> parents;
        for (const SHierarchyNode& node : tree.vecNodes)
        {
            parents.insert(node.uParentId);
        }
        for (const SHierarchyNode& node : tree.vecNodes)
        {
            if (parents.contains(node.uNodeId) && !leafIds.contains(node.uNodeId))
            {
                vecGroups.push_back({tree.tree, node.uNodeId, {}});
            }
        }
    }
    if (vecGroups.size() != scene.vecPartitions.size())
    {
        strError = "number of groups differs from the number of partitions";
        return std::nullopt;
    }
    for (std::size_t i = 0; i < vecGroups.size(); ++i)
    {
        vecGroups[i].partition = scene.vecPartitions[i];
    }
    return vecGroups;
}

} // namespace amber::formats
