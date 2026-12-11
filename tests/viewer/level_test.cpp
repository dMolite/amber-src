/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_test.cpp
 * Purpose: Tests of building the model of one object of an open level and the
 *          placements of a level.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/level.hpp"

#include "support/level_region.hpp"
#include "support/object_container.hpp"
#include "toolkit/level_structure.hpp"

#include <doctest/doctest.h>

using SIds = amber::tests::SObjectContainerIds;
using SRegionIds = amber::tests::SLevelRegionIds;

TEST_CASE("the model of one object is built with its material")
{
    const amber::formats::CContainer container = amber::tests::MakeObjectContainer();
    const amber::formats::SContainerEntry* pObject = container.FindById(SIds::OBJECT);
    REQUIRE(pObject != nullptr);

    const auto model = amber::ReadLevelModel(container, *pObject, nullptr);
    REQUIRE(model.has_value());
    CHECK(model->strName == "Rock01");
    CHECK(model->bHasMapping);
    CHECK(model->mesh.vecVertices.size() == 3);
    REQUIRE(model->vecSlots.size() == 1);
    CHECK(model->vecSlots[0].color.flX == doctest::Approx(10.0F / 255.0F));
    // The slot names a texture, but without texture files none is found.
    CHECK(model->vecSlots[0].bNamesTexture);
    CHECK_FALSE(model->vecSlots[0].uTextureId.has_value());

    // A block that is no object has no model.
    const amber::formats::SContainerEntry* pGeometry = container.FindById(SIds::GEOMETRY);
    REQUIRE(pGeometry != nullptr);
    CHECK_FALSE(amber::ReadLevelModel(container, *pGeometry, nullptr).has_value());
}

TEST_CASE("the placements of a level keep their position in the region")
{
    const amber::formats::CContainer container = amber::tests::MakeObjectContainer();
    const amber::toolkit::SRegionWithTable regionWithTable = amber::tests::MakeLevelRegion();
    const std::vector<amber::formats::SPlacement>& vecRegion = regionWithTable.region.vecPlacements;

    const auto level = amber::BuildLevel(container, vecRegion, &regionWithTable.table, nullptr);
    REQUIRE(level.has_value());
    REQUIRE(level->vecModels.size() == 1);
    // The object of placement 1 is not in the file, so it is left out.
    REQUIRE(level->vecPlacements.size() == 2);
    CHECK(level->vecPlacements[0].uPlacement == 0);
    CHECK(level->vecPlacements[1].uPlacement == 2);
    CHECK(level->vecPlacements[1].flScale == doctest::Approx(2.0F));
    CHECK_FALSE(level->vecPlacements[0].bHidden);

    // The positions name the same placements as the structure of the level.
    const amber::toolkit::SLevelStructure structure = amber::toolkit::BuildLevelStructure(container, regionWithTable);
    for (const amber::SLevelPlacement& placement : level->vecPlacements)
    {
        REQUIRE(placement.uPlacement < structure.vecPlacements.size());
        const amber::formats::SPlacement& original = structure.vecPlacements[placement.uPlacement].placement;
        CHECK(original.uObjectId == SIds::OBJECT);
        CHECK(original.flScale == doctest::Approx(placement.flScale));
    }
    CHECK(structure.vecPlacements[2].placement.uNameKey == SRegionIds::NAMELESS_KEY);
}

TEST_CASE("the placements of a level are shown without a value table")
{
    const amber::formats::CContainer container = amber::tests::MakeObjectContainer();
    const amber::toolkit::SRegionWithTable regionWithTable = amber::tests::MakeLevelRegion();

    const auto level = amber::BuildLevel(container, regionWithTable.region.vecPlacements, nullptr, nullptr);
    REQUIRE(level.has_value());
    REQUIRE(level->vecPlacements.size() == 2);
    CHECK(level->vecPlacements[1].uPlacement == 2);
    CHECK_FALSE(level->fog.has_value());
    CHECK(level->strTerrainName.empty());
}

TEST_CASE("a placement whose property Visible is false is hidden")
{
    const amber::formats::CContainer container = amber::tests::MakeObjectContainer();
    amber::toolkit::SRegionWithTable regionWithTable = amber::tests::MakeLevelRegion();
    amber::formats::SValueTable& table = regionWithTable.table;
    // Property set 3 gets the member "Visible" = false.
    table.vecStrings.push_back({"Visible", 1});
    table.vecValues.push_back({2, 0, false});
    std::get<amber::formats::ValueGroup>(table.vecValues[3].content).push_back(4);

    const auto level = amber::BuildLevel(container, regionWithTable.region.vecPlacements, &table, nullptr);
    REQUIRE(level.has_value());
    REQUIRE(level->vecPlacements.size() == 2);
    CHECK_FALSE(level->vecPlacements[0].bHidden);
    CHECK(level->vecPlacements[1].bHidden);
}
