/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_details.cpp
 * Purpose: The fields and tables of scene blocks, see scene_details.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/scene_details.hpp"

#include "formats/text.hpp"
#include "toolkit/entry_fields.hpp"

#include <cmath>
#include <format>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

namespace amber::toolkit
{

namespace
{

using fields::AddCells;
using fields::AddTable;
using fields::Float;
using fields::Hex;
using fields::Number;

struct SFlagName
{
    std::uint32_t uBit;
    const char* szName;
};

constexpr std::array<SFlagName, 6> PARTITION_FLAGS = {{
    {formats::partition_flag::ALWAYS, "always"},
    {formats::partition_flag::STATIC, "static"},
    {formats::partition_flag::CACHE_INTERSECTING, "cache intersecting"},
    {formats::partition_flag::SMALL_STATIC, "small static"},
    {formats::partition_flag::OCCLUDER, "occluder"},
    {formats::partition_flag::TERRAIN, "terrain"},
}};

constexpr std::array<SFlagName, 5> TRANSFORM_FLAGS = {{
    {formats::transform_flag::VISIBLE, "visible"},
    {formats::transform_flag::CULLING, "culling"},
    {formats::transform_flag::SHADOW_CULLING, "shadow culling"},
    {formats::transform_flag::CACHE_INTERSECTING, "cache intersecting"},
    {formats::transform_flag::NO_CACHE, "no cache"},
}};

// "00000510 static, small static" with the names of the known bits.
std::string FlagText(std::uint32_t uFlags, std::span<const SFlagName> names, std::string strFirst = {})
{
    std::string strNames = std::move(strFirst);
    for (const SFlagName& name : names)
    {
        if ((uFlags & name.uBit) != 0)
        {
            strNames += strNames.empty() ? "" : ", ";
            strNames += name.szName;
        }
    }
    return strNames.empty() ? Hex(uFlags) : Hex(uFlags) + " " + strNames;
}

std::string VectorText(const SVector3& vector)
{
    return Float(vector.flX) + ", " + Float(vector.flY) + ", " + Float(vector.flZ);
}

std::string QuaternionText(const formats::SQuaternion& rotation)
{
    return std::format("w {}, x {}, y {}, z {}", rotation.flW, rotation.flX, rotation.flY, rotation.flZ);
}

void AddField(SEntrySection& section, std::string strLabel, std::string strValue)
{
    section.vecFields.push_back({std::move(strLabel), std::move(strValue), std::nullopt});
}

// The name of a CRC32 with the number, or the number alone.
std::string NamedNumber(const SSceneIndex& index, std::uint32_t uNumber)
{
    const std::string strName = index.NameOf(uNumber);
    return strName.empty() ? Hex(uNumber) : Hex(uNumber) + " " + strName;
}

std::string_view NameSourceText(ESceneName source)
{
    switch (source)
    {
        case ESceneName::PLACEMENT:
            return "a placement";
        case ESceneName::PART:
            return "a part of a placement";
        case ESceneName::LEVEL:
            return "the whole level";
        case ESceneName::UNKNOWN:
            break;
    }
    return "not known";
}

std::string_view TreeName(formats::ETree tree)
{
    switch (tree)
    {
        case formats::ETree::HIERARCHY:
            return "Hierarchy";
        case formats::ETree::TRIGGER:
            return "TriggerHierarchy";
        case formats::ETree::TERRAIN:
            break;
    }
    return "TerrainHierarchy";
}

void DescribeHeader(const SSceneIndex& index, SEntrySection& content)
{
    const formats::SSceneHeader& header = index.scene.header;
    content.vecFields.push_back(Number("Version", header.uVersion));
    AddField(content, "Level file", header.strLevelPath);
    AddField(content, "Names from", index.placements ? index.strLevelPath : "none, " + index.strLevelError);
    content.vecFields.push_back(Number("Numbered blocks", index.vecBlocks.size()));
}

void DescribeTree(const SSceneIndex& index, formats::ETree tree, const std::vector<formats::SHierarchyNode>& vecNodes,
                  SEntrySection& content, std::vector<SEntryTable>& vecTables)
{
    content.vecFields.push_back(Number("Nodes", vecNodes.size()));
    if (!index.vecGroups.empty())
    {
        std::size_t uGroups = 0;
        for (const formats::SSceneGroup& group : index.vecGroups)
        {
            uGroups += group.tree == tree ? 1 : 0;
        }
        content.vecFields.push_back(Number("Groups", uGroups));
    }
    SEntryTable* pTable = AddTable(vecTables, "Nodes", {"#", "Node", "Name", "Parent", "Parent name"}, vecNodes.size());
    if (pTable == nullptr)
    {
        return;
    }
    // The node of a block links to it.
    pTable->linkColumn = 1;
    pTable->vecTargets.reserve(vecNodes.size());
    for (std::size_t uNode = 0; uNode < vecNodes.size(); ++uNode)
    {
        const formats::SHierarchyNode& node = vecNodes[uNode];
        pTable->vecCells.push_back(std::to_string(uNode));
        pTable->vecCells.push_back(Hex(node.uNodeId));
        pTable->vecCells.push_back(index.NameOf(node.uNodeId));
        pTable->vecCells.push_back(node.uParentId == 0 ? "none" : Hex(node.uParentId));
        pTable->vecCells.push_back(node.uParentId == 0 ? "" : index.NameOf(node.uParentId));
        const SSceneBlockInfo* pBlock = index.FindByNumber(node.uNodeId);
        pTable->vecTargets.push_back(pBlock != nullptr ? std::optional(pBlock->block.uEntryId) : std::nullopt);
    }
}

void DescribePartitions(const SSceneIndex& index, SEntrySection& content, std::vector<SEntryTable>& vecTables)
{
    const std::vector<formats::SPartition>& vecPartitions = index.scene.vecPartitions;
    content.vecFields.push_back(Number("Boxes", vecPartitions.size()));
    if (index.vecGroups.empty())
    {
        AddField(content, "Groups", "not known without the level file");
    }
    SEntryTable* pTable =
        AddTable(vecTables, "Boxes", {"#", "Tree", "Group", "Flags", "X", "Y", "Z", "Half X", "Half Y", "Half Z"},
                 vecPartitions.size());
    if (pTable == nullptr)
    {
        return;
    }
    for (std::size_t uBox = 0; uBox < vecPartitions.size(); ++uBox)
    {
        const formats::SPartition& partition = vecPartitions[uBox];
        pTable->vecCells.push_back(std::to_string(uBox));
        if (uBox < index.vecGroups.size())
        {
            pTable->vecCells.emplace_back(TreeName(index.vecGroups[uBox].tree));
            pTable->vecCells.push_back(Hex(index.vecGroups[uBox].uNodeId));
        }
        else
        {
            pTable->vecCells.emplace_back();
            pTable->vecCells.emplace_back();
        }
        const std::uint32_t uPriority = partition.uFlags & formats::partition_flag::PRIORITY_MASK;
        pTable->vecCells.push_back(
            FlagText(partition.uFlags, PARTITION_FLAGS, uPriority != 0 ? std::format("priority {}", uPriority) : ""));
        AddCells(pTable->vecCells, partition.center);
        AddCells(pTable->vecCells, partition.halfSize);
    }
}

void AddTransform(const formats::STransform& transform, std::uint32_t uVersion, SEntrySection& content)
{
    AddField(content, "Position", VectorText(transform.position));
    AddField(content, "Rotation", QuaternionText(transform.rotation));
    AddField(content, "Scale", Float(transform.flScale));
    if (uVersion == formats::SCENE_VERSION_NEW)
    {
        AddField(content, "Flags", FlagText(transform.uFlags, TRANSFORM_FLAGS));
    }
}

void AddCreature(const formats::SCreatureBlock& creature, std::uint32_t uVersion, SEntrySection& content,
                 std::vector<SEntryTable>& vecTables)
{
    AddTransform(creature.transform, uVersion, content);
    std::string strHead;
    for (const float flValue : creature.vecHead)
    {
        strHead += strHead.empty() ? "" : ", ";
        strHead += Float(flValue);
    }
    AddField(content, "Values", strHead);
    content.vecFields.push_back(Number("Records", creature.vecRecords.size()));
    content.vecFields.push_back(Number("Tail bytes", creature.vecTail.size()));
    SEntryTable* pTable = AddTable(vecTables, "Records", {"#", "X", "Y", "Z", "Matrix"}, creature.vecRecords.size());
    if (pTable == nullptr)
    {
        return;
    }
    for (std::size_t uRecord = 0; uRecord < creature.vecRecords.size(); ++uRecord)
    {
        const formats::SCreatureRecord& record = creature.vecRecords[uRecord];
        pTable->vecCells.push_back(std::to_string(uRecord));
        for (const float flValue : record.flPosition)
        {
            pTable->vecCells.push_back(Float(flValue));
        }
        std::string strMatrix;
        for (const float flValue : record.matrix)
        {
            strMatrix += strMatrix.empty() ? "" : " ";
            strMatrix += Float(flValue);
        }
        pTable->vecCells.push_back(std::move(strMatrix));
    }
}

void AddTrigger(const formats::STriggerBlock& trigger, const SSceneBlockInfo& info, SEntrySection& content)
{
    if (trigger.bHasExpression)
    {
        AddField(content, "Expression", fields::HexWords(trigger.expression));
    }
    AddField(content, "Fire count", trigger.iFireCount < 0 ? "no limit" : std::to_string(trigger.iFireCount));
    AddField(content, "First word", Hex(trigger.uUnknown0));
    AddField(content, "Last words", fields::HexWords(trigger.uLastWords));
    content.vecFields.push_back(Number("Class bytes", trigger.vecClassData.size()));
    if (info.triggerLayout && info.triggerLayout->bSequenceWord)
    {
        AddField(content, "Sequence word", Hex(trigger.uSequenceWord));
    }
    if (info.triggerLayout && info.triggerLayout->bActionTail)
    {
        AddField(content, "Action word", Hex(trigger.uActionTail));
    }
}

void AddCamera(const formats::SCameraBlock& camera, SEntrySection& content)
{
    AddField(content, "Position", VectorText(camera.position));
    AddField(content, "Rotation", QuaternionText(camera.rotation));
    AddField(content, "Window", std::format("{} x {} pixels", camera.flWindowWidth, camera.flWindowHeight));
    AddField(content, "Near", Float(camera.flNear));
    AddField(content, "Far", Float(camera.flFar));
    const double dDegrees = 2.0 * std::atan(camera.flTanHalfAngle) * 180.0 / std::numbers::pi;
    AddField(content, "Angle of view", std::format("{:.1f} degrees", dDegrees));
    AddField(content, "Aspect", Float(camera.flAspect));
    AddField(content, "Focal length", Float(camera.flFocalLength));
}

void AddAnimals(const SSceneIndex& index, const std::vector<std::uint32_t>& vecAnimals, SEntrySection& content,
                std::vector<SEntryTable>& vecTables)
{
    content.vecFields.push_back(Number("Animals", vecAnimals.size()));
    SEntryTable* pTable = AddTable(vecTables, "Animals", {"#", "Animal", "Name"}, vecAnimals.size());
    if (pTable == nullptr)
    {
        return;
    }
    pTable->linkColumn = 1;
    for (std::size_t uAnimal = 0; uAnimal < vecAnimals.size(); ++uAnimal)
    {
        pTable->vecCells.push_back(std::to_string(uAnimal));
        pTable->vecCells.push_back(Hex(vecAnimals[uAnimal]));
        pTable->vecCells.push_back(index.NameOf(vecAnimals[uAnimal]));
        const SSceneBlockInfo* pBlock = index.FindByNumber(vecAnimals[uAnimal]);
        pTable->vecTargets.push_back(pBlock != nullptr ? std::optional(pBlock->block.uEntryId) : std::nullopt);
    }
}

void DescribeNumbered(const formats::CContainer& container, const formats::SContainerEntry& entry,
                      const SSceneIndex& index, const SSceneBlockInfo& info, SEntrySection& content,
                      std::vector<SEntryTable>& vecTables, std::string& strError)
{
    AddField(content, "Number", Hex(info.block.uNumber));
    AddField(content, "Resolved name", info.strName.empty() ? "(not known)" : info.strName);
    AddField(content, "Resolved from", std::string(NameSourceText(info.nameSource)));
    if (!info.strClass.empty())
    {
        AddField(content, "Class", info.strClass);
    }
    AddField(content, "Kind", std::string(SceneBlockKindName(info.kind)));

    const std::uint32_t uVersion = index.scene.header.uVersion;
    const auto parsed = ParseSceneBlock(container.GetData(entry), uVersion, info, strError);
    if (!parsed)
    {
        return;
    }
    if (const auto* pTransform = std::get_if<formats::STransform>(&*parsed))
    {
        AddTransform(*pTransform, uVersion, content);
    }
    else if (const auto* pCreature = std::get_if<formats::SCreatureBlock>(&*parsed))
    {
        AddCreature(*pCreature, uVersion, content, vecTables);
    }
    else if (const auto* pGun = std::get_if<formats::SGunBlock>(&*parsed))
    {
        AddTransform(pGun->transform, uVersion, content);
        content.vecFields.push_back(Number("Ammunition", pGun->uAmmunition));
    }
    else if (const auto* pAttached = std::get_if<formats::SAttachedBlock>(&*parsed))
    {
        AddTransform(pAttached->transform, uVersion, content);
        AddField(content, "Target", NamedNumber(index, pAttached->uTargetName));
        AddField(content, "Offset", VectorText(pAttached->offset));
        AddField(content, "Offset rotation", QuaternionText(pAttached->offsetRotation));
    }
    else if (const auto* pTrigger = std::get_if<formats::STriggerBlock>(&*parsed))
    {
        AddTrigger(*pTrigger, info, content);
    }
    else if (const auto* pCamera = std::get_if<formats::SCameraBlock>(&*parsed))
    {
        AddCamera(*pCamera, content);
    }
    else if (const auto* pAnimals = std::get_if<std::vector<std::uint32_t>>(&*parsed))
    {
        AddAnimals(index, *pAnimals, content, vecTables);
    }
    else if (const auto* pTerrain = std::get_if<formats::STerrainSettings>(&*parsed))
    {
        AddField(content, "Pixel tolerance", Float(pTerrain->flPixelTolerance));
        AddField(content, "Pixel tolerance far", Float(pTerrain->flPixelToleranceFar));
        AddField(content, "No texture distance", Float(pTerrain->flNoTextureDistance));
        AddField(content, "No dynamic texture distance", Float(pTerrain->flNoDynamicTextureDistance));
    }
    else
    {
        AddField(content, "Content", "not understood");
    }
}

} // namespace

void DescribeSceneBlock(const formats::CContainer& container, const formats::SContainerEntry& entry,
                        const SSceneIndex& index, SEntrySection& content, std::vector<SEntryTable>& vecTables,
                        std::string& strError)
{
    if (const SSceneBlockInfo* pInfo = index.FindByEntry(entry.uId))
    {
        DescribeNumbered(container, entry, index, *pInfo, content, vecTables, strError);
        return;
    }
    const std::string* pName = container.FindName(entry.uKey);
    if (pName == nullptr)
    {
        return;
    }
    if (formats::EqualsIgnoringCase(*pName, "Header"))
    {
        DescribeHeader(index, content);
    }
    else if (formats::EqualsIgnoringCase(*pName, "Partitions"))
    {
        DescribePartitions(index, content, vecTables);
    }
    else if (formats::EqualsIgnoringCase(*pName, "Hierarchy"))
    {
        DescribeTree(index, formats::ETree::HIERARCHY, index.scene.vecHierarchy, content, vecTables);
    }
    else if (formats::EqualsIgnoringCase(*pName, "TriggerHierarchy"))
    {
        DescribeTree(index, formats::ETree::TRIGGER, index.scene.vecTriggerHierarchy, content, vecTables);
    }
    else if (formats::EqualsIgnoringCase(*pName, "TerrainHierarchy"))
    {
        DescribeTree(index, formats::ETree::TERRAIN, index.scene.vecTerrainHierarchy, content, vecTables);
    }
}

} // namespace amber::toolkit
