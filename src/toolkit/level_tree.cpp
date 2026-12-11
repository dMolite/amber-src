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

SLevelTreeMatches MatchLevelTree(const SLevelTree& tree, std::string_view strText)
{
    const std::vector<SLevelNode>& vecNodes = tree.vecNodes;
    SLevelTreeMatches matches;
    matches.vecHit.assign(vecNodes.size(), false);
    matches.vecOnPath.assign(vecNodes.size(), false);
    for (std::size_t uNode = 0; uNode < vecNodes.size(); ++uNode)
    {
        if (!MatchesLevelNode(vecNodes[uNode], strText))
        {
            continue;
        }
        matches.vecHit[uNode] = true;
        ++matches.uHits;
        for (std::size_t uParent = vecNodes[uNode].uParent; uParent != NO_PARENT && !matches.vecOnPath[uParent];
             uParent = vecNodes[uParent].uParent)
        {
            matches.vecOnPath[uParent] = true;
        }
    }
    return matches;
}

namespace
{

class CRowCollector
{
public:
    CRowCollector(const SLevelTree& tree, const std::vector<bool>& vecOpen, const SLevelTreeMatches* pMatches)
        : m_vecNodes(tree.vecNodes), m_vecOpen(vecOpen), m_pMatches(pMatches)
    {
    }

    std::vector<std::size_t> Collect()
    {
        AddChildren(0, m_vecNodes.size(), false);
        return std::move(m_vecRows);
    }

private:
    // Whether the node shows below a parent that is no hit and not inside one.
    bool OnSearchPath(std::size_t uNode) const
    {
        return m_pMatches == nullptr || m_pMatches->vecHit[uNode] || m_pMatches->vecOnPath[uNode];
    }

    void AddChildren(std::size_t uFirst, std::size_t uEnd, bool bInsideHit)
    {
        for (std::size_t uChild = uFirst; uChild < uEnd; uChild = m_vecNodes[uChild].uEnd)
        {
            if (bInsideHit || OnSearchPath(uChild))
            {
                AddRow(uChild, bInsideHit);
            }
        }
    }

    void AddRow(std::size_t uNode, bool bInsideHit)
    {
        m_vecRows.push_back(uNode);
        const bool bOpen = m_vecOpen[uNode];
        bool bExpand = bOpen;
        if (m_pMatches != nullptr)
        {
            bInsideHit = bInsideHit || m_pMatches->vecHit[uNode];
            bExpand = m_pMatches->vecOnPath[uNode] || (bInsideHit && bOpen);
        }
        if (bExpand)
        {
            AddChildren(uNode + 1, m_vecNodes[uNode].uEnd, bInsideHit);
        }
    }

    const std::vector<SLevelNode>& m_vecNodes;
    const std::vector<bool>& m_vecOpen;
    const SLevelTreeMatches* m_pMatches;
    std::vector<std::size_t> m_vecRows;
};

} // namespace

std::vector<std::size_t> VisibleLevelRows(const SLevelTree& tree, const std::vector<bool>& vecOpen,
                                          const SLevelTreeMatches* pMatches)
{
    return CRowCollector(tree, vecOpen, pMatches).Collect();
}

std::optional<std::size_t> FindBlockNode(const SLevelTree& tree, std::uint32_t uBlockId)
{
    for (std::size_t uNode = 0; uNode < tree.vecNodes.size(); ++uNode)
    {
        const SLevelNode& node = tree.vecNodes[uNode];
        // A placement and a property set stand for the region and value table.
        if (node.uBlockId == uBlockId && node.kind != ELevelNode::PLACEMENT && node.kind != ELevelNode::PROPERTIES &&
            node.kind != ELevelNode::CLASS)
        {
            return uNode;
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> FindPlacementNode(const SLevelTree& tree, std::size_t uPlacement)
{
    for (std::size_t uNode = 0; uNode < tree.vecNodes.size(); ++uNode)
    {
        const SLevelNode& node = tree.vecNodes[uNode];
        if (node.kind == ELevelNode::PLACEMENT && node.uIndex == uPlacement)
        {
            return uNode;
        }
    }
    return std::nullopt;
}

} // namespace amber::toolkit
