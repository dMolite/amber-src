/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_tree.cpp
 * Purpose: The structure of a level as a tree for a list, see level_tree.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/level_tree.hpp"

#include "formats/text.hpp"
#include "toolkit/level.hpp"

#include <array>
#include <format>
#include <map>
#include <utility>

namespace amber::toolkit
{

namespace
{

std::string HexId(std::uint32_t uId)
{
    return std::format("{:08X}", uId);
}

// The name of the key of the block, its ID if it has none or is not in level.
std::string BlockLabel(const formats::CContainer& level, std::uint32_t uId, formats::EBlockType type)
{
    if (const formats::SContainerEntry* pEntry = FindBlock(level, uId, type))
    {
        if (const std::string* pName = level.FindName(pEntry->uKey))
        {
            return *pName;
        }
    }
    return HexId(uId);
}

class CTreeBuilder
{
public:
    CTreeBuilder(const formats::CContainer& level, const SLevelStructure& structure)
        : m_level(level), m_structure(structure)
    {
    }

    void AddClass(std::string_view strClass, const std::vector<std::size_t>& vecPlacements)
    {
        const std::size_t uClass = Open(ELevelNode::CLASS, NO_PARENT, std::string(strClass), 0);
        m_tree.vecNodes[uClass].uIndex = vecPlacements.size();
        for (const std::size_t uPlacement : vecPlacements)
        {
            AddPlacement(uClass, uPlacement);
        }
        Close(uClass);
    }

    SLevelTree Take()
    {
        return std::move(m_tree);
    }

private:
    void AddPlacement(std::size_t uParent, std::size_t uPlacement)
    {
        const SLevelPlacement& placement = m_structure.vecPlacements[uPlacement];
        std::string strLabel = placement.bNamed ? placement.strName : HexId(placement.placement.uNameKey);
        const std::size_t uNode = Open(ELevelNode::PLACEMENT, uParent, std::move(strLabel), m_structure.uRegionId);
        m_tree.vecNodes[uNode].uIndex = uPlacement;

        if (placement.placement.uPropertySet != 0)
        {
            const std::size_t uProperties =
                Open(ELevelNode::PROPERTIES, uNode, "Properties", m_structure.uValueTableId);
            m_tree.vecNodes[uProperties].uIndex = placement.placement.uPropertySet;
            Close(uProperties);
        }

        const SLevelObject& object = m_structure.vecObjects[placement.uObject];
        const std::size_t uObject =
            Open(ELevelNode::OBJECT, uNode, BlockLabel(m_level, object.uObjectId, formats::EBlockType::OBJECT),
                 object.uObjectId);
        m_tree.vecNodes[uObject].uIndex = placement.uObject;
        m_tree.vecNodes[uObject].uUses = object.vecPlacements.size();
        m_tree.vecNodes[uObject].strError = object.strError;
        AddPart(uObject, ELevelNode::GEOMETRY, object.uGeometryId, formats::EBlockType::GEOMETRY,
                object.uGeometryMaterialId);
        AddPart(uObject, ELevelNode::MAPPING, object.uMappingId, formats::EBlockType::MAPPING,
                object.uMappingMaterialId);
        Close(uObject);
        Close(uNode);
    }

    void AddPart(std::size_t uParent, ELevelNode kind, std::uint32_t uId, formats::EBlockType type,
                 std::uint32_t uMaterialId)
    {
        if (uId == 0)
        {
            return;
        }
        const std::size_t uPart = Open(kind, uParent, BlockLabel(m_level, uId, type), uId);
        if (uMaterialId != 0)
        {
            const std::size_t uMaterial =
                Open(ELevelNode::MATERIAL, uPart, BlockLabel(m_level, uMaterialId, formats::EBlockType::MATERIAL),
                     uMaterialId);
            Close(uMaterial);
        }
        Close(uPart);
    }

    std::size_t Open(ELevelNode kind, std::size_t uParent, std::string strLabel, std::uint32_t uBlockId)
    {
        SLevelNode& node = m_tree.vecNodes.emplace_back();
        node.kind = kind;
        node.uParent = uParent;
        node.uDepth = uParent == NO_PARENT ? 0 : m_tree.vecNodes[uParent].uDepth + 1;
        node.strLabel = std::move(strLabel);
        node.uBlockId = uBlockId;
        return m_tree.vecNodes.size() - 1;
    }

    void Close(std::size_t uNode)
    {
        m_tree.vecNodes[uNode].uEnd = m_tree.vecNodes.size();
    }

    const formats::CContainer& m_level;
    const SLevelStructure& m_structure;
    SLevelTree m_tree;
};

} // namespace

std::string_view LevelNodeKindName(ELevelNode kind)
{
    switch (kind)
    {
        case ELevelNode::CLASS:
            return "class";
        case ELevelNode::PLACEMENT:
            return "placement";
        case ELevelNode::PROPERTIES:
            return "properties";
        case ELevelNode::OBJECT:
            return "object";
        case ELevelNode::GEOMETRY:
            return "geometry";
        case ELevelNode::MAPPING:
            return "mapping";
        case ELevelNode::MATERIAL:
            return "material";
    }
    return "unknown";
}

SLevelTree BuildLevelTree(const formats::CContainer& level, const SLevelStructure& structure)
{
    std::map<std::string, std::vector<std::size_t>> classes;
    std::vector<std::size_t> vecNoClass;
    for (std::size_t uPlacement = 0; uPlacement < structure.vecPlacements.size(); ++uPlacement)
    {
        const std::string& strClass = structure.vecPlacements[uPlacement].strClass;
        (strClass.empty() ? vecNoClass : classes[strClass]).push_back(uPlacement);
    }

    CTreeBuilder builder(level, structure);
    for (const auto& [strClass, vecPlacements] : classes)
    {
        builder.AddClass(strClass, vecPlacements);
    }
    if (!vecNoClass.empty())
    {
        builder.AddClass(NO_CLASS, vecNoClass);
    }
    return builder.Take();
}

bool MatchesLevelNode(const SLevelNode& node, std::string_view strText)
{
    if (strText.empty() || formats::ContainsIgnoringCase(node.strLabel, strText))
    {
        return true;
    }
    // Only a part of eight hex digits can be in an ID; this saves writing the
    // ID of every node for most searches.
    constexpr std::size_t HEX_DIGITS = 8;
    if (node.uBlockId == 0 || strText.size() > HEX_DIGITS ||
        strText.find_first_not_of("0123456789ABCDEFabcdef") != std::string_view::npos)
    {
        return false;
    }
    constexpr std::string_view DIGITS = "0123456789ABCDEF";
    std::array<char, HEX_DIGITS> hex{};
    for (std::size_t uDigit = 0; uDigit < HEX_DIGITS; ++uDigit)
    {
        hex[uDigit] = DIGITS[(node.uBlockId >> (4 * (HEX_DIGITS - 1 - uDigit))) & 0xFU];
    }
    return formats::ContainsIgnoringCase(std::string_view(hex.data(), hex.size()), strText);
}

std::vector<std::size_t> FilterLevelTree(const SLevelTree& tree, std::string_view strText)
{
    const std::vector<SLevelNode>& vecNodes = tree.vecNodes;
    std::vector<bool> vecShown(vecNodes.size(), strText.empty());
    if (!strText.empty())
    {
        std::size_t uNode = 0;
        while (uNode < vecNodes.size())
        {
            const SLevelNode& node = vecNodes[uNode];
            if (!MatchesLevelNode(node, strText))
            {
                ++uNode;
                continue;
            }
            for (std::size_t uParent = node.uParent; uParent != NO_PARENT && !vecShown[uParent];
                 uParent = vecNodes[uParent].uParent)
            {
                vecShown[uParent] = true;
            }
            // Everything below a hit is shown, so it needs no test of its own.
            for (std::size_t uBelow = uNode; uBelow < node.uEnd; ++uBelow)
            {
                vecShown[uBelow] = true;
            }
            uNode = node.uEnd;
        }
    }

    std::vector<std::size_t> vecResult;
    for (std::size_t uNode = 0; uNode < vecNodes.size(); ++uNode)
    {
        if (vecShown[uNode])
        {
            vecResult.push_back(uNode);
        }
    }
    return vecResult;
}

} // namespace amber::toolkit
