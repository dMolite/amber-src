/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_structure_test.cpp
 * Purpose: Tests of joining the placements of a level with their class and
 *          with the object, geometry, mapping and materials they show.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/level_region.hpp"
#include "support/object_container.hpp"
#include "toolkit/level_structure.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;
using SIds = amber::tests::SObjectContainerIds;
using SRegionIds = amber::tests::SLevelRegionIds;

TEST_CASE("the structure knows which object is a copy of which")
{
    amber::toolkit::SRegionWithTable region = amber::tests::MakeLevelRegion();
    // The property set of the second placement, of the missing object, names
    // the rock.
    region.table.vecStrings.push_back({"Mesh", 1});
    region.table.vecValues.push_back({2, 0, std::string("rock01")});
    region.table.vecValues.push_back({0, 0, formats::ValueGroup{4}});
    region.region.vecPlacements[1].uPropertySet = 5;
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    const toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, std::move(region));
    REQUIRE(structure.modelTemplates.size() == 1);
    CHECK(structure.modelTemplates.at(SRegionIds::MISSING_OBJECT) == SIds::OBJECT);
}

TEST_CASE("placements are joined with their class and the parts of their object")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    const toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());
    CHECK(structure.uRegionId == SRegionIds::REGION);
    CHECK(structure.uValueTableId == SRegionIds::VALUE_TABLE);

    REQUIRE(structure.vecPlacements.size() == 3);
    const toolkit::SLevelPlacement& first = structure.vecPlacements[0];
    CHECK(first.strName == "Rock01");
    CHECK(first.bNamed);
    CHECK(first.strClass == "CInstance");
    CHECK(first.placement.position.flZ == doctest::Approx(3.0F));
    CHECK(structure.vecPlacements[1].strClass.empty());
    CHECK_FALSE(structure.vecPlacements[2].bNamed);
    // A property set without Class gives no class.
    CHECK(structure.vecPlacements[2].strClass.empty());

    REQUIRE(structure.vecObjects.size() == 2);
    const toolkit::SLevelObject& rock = structure.vecObjects[first.uObject];
    CHECK(rock.uObjectId == SIds::OBJECT);
    CHECK(rock.uGeometryId == SIds::GEOMETRY);
    CHECK(rock.uMappingId == SIds::MAPPING);
    // A model of triangles has no material of its own.
    CHECK(rock.uGeometryMaterialId == 0);
    CHECK(rock.uMappingMaterialId == SIds::MATERIAL);
    CHECK(rock.vecPlacements == std::vector<std::size_t>{0, 2});
    CHECK(rock.strError.empty());
    CHECK(structure.vecPlacements[2].uObject == first.uObject);

    const toolkit::SLevelObject& missing = structure.vecObjects[structure.vecPlacements[1].uObject];
    CHECK(missing.strError == "object 00000063 is not in the file");
    CHECK(structure.objectsById.at(SRegionIds::MISSING_OBJECT) == structure.vecPlacements[1].uObject);
}

TEST_CASE("a level without a region has no structure")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    std::string strError;
    CHECK_FALSE(toolkit::ReadLevelStructure(level, strError));
    CHECK(strError == "the level file has no region");
}
