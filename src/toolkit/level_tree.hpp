/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_tree.hpp
 * Purpose: The structure of a level as a tree for a list: placements grouped
 *          by class, each with its property set and object, the object with
 *          its geometry and mapping and their materials. A search opens the
 *          path to every hit.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "toolkit/level_structure.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace amber::toolkit
{

enum class ELevelNode
{
    CLASS,
    PLACEMENT,
    PROPERTIES,
    OBJECT,
    GEOMETRY,
    MAPPING,
    MATERIAL,
};

// The name of the kind of a node, such as "geometry".
std::string_view LevelNodeKindName(ELevelNode kind);

inline constexpr std::size_t NO_PARENT = std::numeric_limits<std::size_t>::max();

// The text of the group of placements without a class.
inline constexpr std::string_view NO_CLASS = "(no class)";

struct SLevelNode
{
    ELevelNode kind = ELevelNode::CLASS;
    // 0 for a class.
    std::uint32_t uDepth = 0;
    // Position of the parent in SLevelTree::vecNodes, NO_PARENT for a class.
    std::size_t uParent = NO_PARENT;
    // One past the last node below this one; the nodes below follow it.
    std::size_t uEnd = 0;
    // The class, the name of the placement or the name of the block. A node
    // without a name has its ID as eight hex digits.
    std::string strLabel;
    // The block to select for the node: the region for a placement, the value
    // table for a property set, the block itself for the others. 0 for a
    // class.
    std::uint32_t uBlockId = 0;
    // For a placement its position in SLevelStructure::vecPlacements, for a
    // property set its group in the value table, for an object its position in
    // SLevelStructure::vecObjects, for a class the number of its placements.
    std::size_t uIndex = 0;
    // For an object the number of placements that show it.
    std::size_t uUses = 0;
    // For an object why it or one of its parts cannot be read.
    std::string strError;
};

struct SLevelTree
{
    // Depth first: every node is followed by the nodes below it.
    std::vector<SLevelNode> vecNodes;
};

// The classes are sorted by name, the group without a class comes last. The
// placements of a class keep the order of the region. level gives the names
// of the blocks.
SLevelTree BuildLevelTree(const formats::CContainer& level, const SLevelStructure& structure);

// Whether the label or the block ID as eight hex digits of the node contains
// strText, case does not matter.
bool MatchesLevelNode(const SLevelNode& node, std::string_view strText);

// The nodes that a search text hits and the nodes above them, one flag per
// node of the tree.
struct SLevelTreeMatches
{
    std::vector<bool> vecHit;
    // Set for a node with a hit below it.
    std::vector<bool> vecOnPath;
    std::size_t uHits = 0;
};

SLevelTreeMatches MatchLevelTree(const SLevelTree& tree, std::string_view strText);

// Positions in vecNodes of the rows to show, in tree order. vecOpen tells for
// each node whether the user opened its branch. With pMatches only the hits
// and the nodes on the path to them show, the path open by itself; below a
// hit its branches show as the user opened them.
std::vector<std::size_t> VisibleLevelRows(const SLevelTree& tree, const std::vector<bool>& vecOpen,
                                          const SLevelTreeMatches* pMatches);

// The first node that is the block uBlockId itself: an object, geometry,
// mapping or material. Nothing for other blocks, such as the region.
std::optional<std::size_t> FindBlockNode(const SLevelTree& tree, std::uint32_t uBlockId);

// The node of the placement at uPlacement in SLevelStructure::vecPlacements.
std::optional<std::size_t> FindPlacementNode(const SLevelTree& tree, std::size_t uPlacement);

} // namespace amber::toolkit
