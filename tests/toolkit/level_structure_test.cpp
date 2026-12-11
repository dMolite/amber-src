/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_structure_test.cpp
 * Purpose: Tests of joining the placements of a level with their class and
 *          with the object, geometry, mapping and materials they show.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/object_container.hpp"
#include "toolkit/level_structure.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;
using SIds = amber::tests::SObjectContainerIds;

namespace
{

constexpr std::uint32_t MISSING_OBJECT = 99;
constexpr std::uint32_t NAMELESS_KEY = 77;

// Two placements of the rock, one with the class CInstance; one of an object
// that is not in the file; one without a name.
toolkit::SRegionWithTable MakeRegionWithTable()
{
    toolkit::SRegionWithTable result;
    result.uRegionId = 0x80000001;
    result.uValueTableId = 0x80000002;
    result.table.vecStrings = {{"Set", 1}, {"Class", 1}};
    result.table.vecValues = {
        {0, 0, std::string("unused")},
        {1, 0, std::string("CInstance")},
        {0, 0, formats::ValueGroup{1}},
        {0, 0, formats::ValueGroup{}},
    };
    result.region.vecPlacements = {
        {SIds::OBJECT, SIds::OBJECT_KEY, {1, 2, 3}, {}, 1.0F, 2},
        {MISSING_OBJECT, SIds::OBJECT_KEY, {}, {}, 1.0F, 0},
        {SIds::OBJECT, NAMELESS_KEY, {}, {}, 2.0F, 3},
    };
    return result;
}

} // namespace

TEST_CASE("placements are joined with their class and the parts of their object")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    const toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, MakeRegionWithTable());
    CHECK(structure.uRegionId == 0x80000001);
    CHECK(structure.uValueTableId == 0x80000002);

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
    CHECK(structure.objectsById.at(MISSING_OBJECT) == structure.vecPlacements[1].uObject);
}

TEST_CASE("a level without a region has no structure")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    std::string strError;
    CHECK_FALSE(toolkit::ReadLevelStructure(level, strError));
    CHECK(strError == "the level file has no region");
}
