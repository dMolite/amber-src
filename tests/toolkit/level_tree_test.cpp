/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_tree_test.cpp
 * Purpose: Tests of the tree of a level: grouping by class, the nodes below a
 *          placement and filtering with the path to every hit.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/level_region.hpp"
#include "support/object_container.hpp"
#include "toolkit/level_tree.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;
using SIds = amber::tests::SObjectContainerIds;
using SRegionIds = amber::tests::SLevelRegionIds;
using toolkit::ELevelNode;

namespace
{

toolkit::SLevelTree MakeTree()
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    const toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());
    return toolkit::BuildLevelTree(level, structure);
}

std::vector<ELevelNode> Kinds(const toolkit::SLevelTree& tree)
{
    std::vector<ELevelNode> vecKinds;
    for (const toolkit::SLevelNode& node : tree.vecNodes)
    {
        vecKinds.push_back(node.kind);
    }
    return vecKinds;
}

} // namespace

TEST_CASE("the tree of a level groups the placements by class")
{
    const toolkit::SLevelTree tree = MakeTree();
    const std::vector<ELevelNode> vecExpected = {
        ELevelNode::CLASS,     ELevelNode::PLACEMENT, ELevelNode::PROPERTIES, ELevelNode::OBJECT,
        ELevelNode::GEOMETRY,  ELevelNode::MAPPING,   ELevelNode::MATERIAL,   ELevelNode::CLASS,
        ELevelNode::PLACEMENT, ELevelNode::OBJECT,    ELevelNode::PLACEMENT,  ELevelNode::PROPERTIES,
        ELevelNode::OBJECT,    ELevelNode::GEOMETRY,  ELevelNode::MAPPING,    ELevelNode::MATERIAL,
    };
    REQUIRE(Kinds(tree) == vecExpected);
    const std::vector<toolkit::SLevelNode>& vecNodes = tree.vecNodes;

    CHECK(vecNodes[0].strLabel == "CInstance");
    CHECK(vecNodes[0].uIndex == 1);
    CHECK(vecNodes[0].uParent == toolkit::NO_PARENT);
    CHECK(vecNodes[0].uEnd == 7);
    CHECK(vecNodes[7].strLabel == std::string(toolkit::NO_CLASS));
    CHECK(vecNodes[7].uIndex == 2);
    CHECK(vecNodes[7].uEnd == 16);

    const toolkit::SLevelNode& placement = vecNodes[1];
    CHECK(placement.strLabel == "Rock01");
    CHECK(placement.uBlockId == SRegionIds::REGION);
    CHECK(placement.uIndex == 0);
    CHECK(placement.uDepth == 1);
    CHECK(placement.uParent == 0);
    CHECK(vecNodes[2].uBlockId == SRegionIds::VALUE_TABLE);
    CHECK(vecNodes[2].uIndex == 2);

    const toolkit::SLevelNode& object = vecNodes[3];
    CHECK(object.uBlockId == SIds::OBJECT);
    CHECK(object.strLabel == "Rock01");
    CHECK(object.uUses == 2);
    CHECK(object.strError.empty());
    // The triangle model has no material, the mapping has one.
    CHECK(vecNodes[4].uBlockId == SIds::GEOMETRY);
    CHECK(vecNodes[4].uEnd == 5);
    CHECK(vecNodes[6].uBlockId == SIds::MATERIAL);
    CHECK(vecNodes[6].uParent == 5);
    CHECK(vecNodes[6].uDepth == 4);

    // The object that is not in the file has its ID and the error.
    CHECK(vecNodes[9].strLabel == "00000063");
    CHECK(vecNodes[9].uUses == 1);
    CHECK(vecNodes[9].strError == "object 00000063 is not in the file");
    // A placement without a name shows its key.
    CHECK(vecNodes[10].strLabel == "0000004D");
    CHECK(vecNodes[10].uIndex == 2);
}

TEST_CASE("the rows of the tree of a level follow the open branches")
{
    const toolkit::SLevelTree tree = MakeTree();
    std::vector<bool> vecOpen(tree.vecNodes.size(), false);
    CHECK(toolkit::VisibleLevelRows(tree, vecOpen, nullptr) == std::vector<std::size_t>{0, 7});
    vecOpen[0] = true;
    vecOpen[1] = true;
    // A branch inside a closed one stays hidden.
    vecOpen[3] = false;
    vecOpen[5] = true;
    CHECK(toolkit::VisibleLevelRows(tree, vecOpen, nullptr) == std::vector<std::size_t>{0, 1, 2, 3, 7});
}

TEST_CASE("a search in the tree of a level opens the path to every hit")
{
    const toolkit::SLevelTree tree = MakeTree();
    std::vector<bool> vecOpen(tree.vecNodes.size(), false);

    const toolkit::SLevelTreeMatches none = toolkit::MatchLevelTree(tree, "nothing like this");
    CHECK(none.uHits == 0);
    CHECK(toolkit::VisibleLevelRows(tree, vecOpen, &none).empty());

    // A hit stays closed until the user opens it, then all below it shows.
    const toolkit::SLevelTreeMatches instance = toolkit::MatchLevelTree(tree, "cinst");
    CHECK(instance.uHits == 1);
    CHECK(toolkit::VisibleLevelRows(tree, vecOpen, &instance) == std::vector<std::size_t>{0});
    vecOpen[0] = true;
    CHECK(toolkit::VisibleLevelRows(tree, vecOpen, &instance) == std::vector<std::size_t>{0, 1});
    vecOpen[0] = false;

    const toolkit::SLevelTreeMatches nameless = toolkit::MatchLevelTree(tree, "4d");
    CHECK(nameless.vecHit[10]);
    CHECK(nameless.vecOnPath[7]);
    CHECK(toolkit::VisibleLevelRows(tree, vecOpen, &nameless) == std::vector<std::size_t>{7, 10});

    // A block ID shows every path to it and nothing beside the paths.
    const toolkit::SLevelTreeMatches material = toolkit::MatchLevelTree(tree, "00000004");
    CHECK(material.uHits == 2);
    CHECK(toolkit::VisibleLevelRows(tree, vecOpen, &material) ==
          std::vector<std::size_t>{0, 1, 3, 5, 6, 7, 10, 12, 14, 15});
}

TEST_CASE("blocks and placements are found in the tree of a level")
{
    const toolkit::SLevelTree tree = MakeTree();
    CHECK(toolkit::FindBlockNode(tree, SIds::OBJECT) == 3U);
    CHECK(toolkit::FindBlockNode(tree, SIds::MATERIAL) == 6U);
    // The region and the value table have no node of their own.
    CHECK_FALSE(toolkit::FindBlockNode(tree, SRegionIds::REGION).has_value());
    CHECK_FALSE(toolkit::FindBlockNode(tree, SRegionIds::VALUE_TABLE).has_value());
    CHECK(toolkit::FindPlacementNode(tree, 2) == 10U);
    CHECK_FALSE(toolkit::FindPlacementNode(tree, 3).has_value());
}

TEST_CASE("the kinds of the nodes of a level have names")
{
    CHECK(std::string(toolkit::LevelNodeKindName(ELevelNode::PROPERTIES)) == "properties");
    CHECK(std::string(toolkit::LevelNodeKindName(ELevelNode::MATERIAL)) == "material");
}
