/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_test.cpp
 * Purpose: Tests of building the model of one object of an open level and the
 *          placements of a level.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/level.hpp"

#include "support/level_region.hpp"
#include "support/object_container.hpp"
#include "toolkit/level_structure.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using SIds = amber::tests::SObjectContainerIds;
using SRegionIds = amber::tests::SLevelRegionIds;

namespace
{

// Block IDs of the objects of MakeCopies; the other blocks of an object follow
// its ID. Its key is its ID too.
constexpr std::uint32_t TEMPLATE = 10;
constexpr std::uint32_t COPY = 20;
constexpr std::uint32_t OTHER_TRIANGLES = 30;
constexpr std::uint32_t OWN_TEXTURE = 40;
constexpr std::uint32_t TEXTURE_KEY = 50;
constexpr std::uint32_t OWN_TEXTURE_KEY = 51;
constexpr std::uint32_t EMPTY_KEY = 52;

struct SCopies
{
    amber::formats::CContainer container;
    std::vector<amber::formats::SPlacement> vecPlacements;
    amber::formats::SValueTable table;
};

// The object RaptorA with a texture, and three whose property Mesh names it,
// in another case: two without a texture, of which the second has other
// triangles, and one with its own texture. The second point of all but RaptorA
// is moved to X = 3.
SCopies MakeCopies()
{
    namespace formats = amber::formats;
    namespace tests = amber::tests;
    std::vector<formats::SContainerBlock> vecBlocks;
    std::vector<formats::SPlacement> vecPlacements;
    const auto AddObject = [&](std::uint32_t uId, std::vector<std::uint8_t> vecGeometry, std::uint32_t uTextureKey)
    {
        const auto Type = [](formats::EBlockType eType) { return static_cast<std::uint32_t>(eType); };
        vecBlocks.push_back(
            {uId, Type(formats::EBlockType::OBJECT), uId, tests::MakeWords({uId, uId + 1, uId + 2, 0U, 0U, 0U, 0U})});
        vecBlocks.push_back({uId, Type(formats::EBlockType::GEOMETRY), uId + 1, std::move(vecGeometry)});
        vecBlocks.push_back({uId, Type(formats::EBlockType::MAPPING), uId + 2,
                             tests::MakeMappingBlock(uId + 3, uId == TEMPLATE ? 0.75F : 0.5F)});
        vecBlocks.push_back({uId, Type(formats::EBlockType::MATERIAL), uId + 3, tests::MakeMaterialBlock(uTextureKey)});
        // Property set 2 has Mesh.
        vecPlacements.push_back({uId, uId, {}, {}, 1.0F, uId == TEMPLATE ? 0U : 2U});
    };

    const std::vector<std::uint8_t> vecTriangle = tests::MakeTriangleBlock();
    std::vector<std::uint8_t> vecMoved;
    tests::AppendFloats(vecMoved, {3.0F});
    std::vector<std::uint8_t> vecCopy = vecTriangle;
    std::copy(vecMoved.begin(), vecMoved.end(), vecCopy.begin() + 40 + 12);
    std::vector<std::uint8_t> vecOther = vecCopy;
    std::swap(vecOther[tests::TRIANGLE_BLOCK_INDICES + 4], vecOther[tests::TRIANGLE_BLOCK_INDICES + 8]);
    AddObject(TEMPLATE, vecTriangle, TEXTURE_KEY);
    AddObject(COPY, vecCopy, EMPTY_KEY);
    AddObject(OTHER_TRIANGLES, vecOther, EMPTY_KEY);
    AddObject(OWN_TEXTURE, vecCopy, OWN_TEXTURE_KEY);

    const std::vector<formats::SContainerName> vecNames = {{TEMPLATE, 0, "RaptorA"},
                                                           {COPY, 0, "RaptorA-00"},
                                                           {OTHER_TRIANGLES, 0, "RaptorA-01"},
                                                           {OWN_TEXTURE, 0, "RaptorA-02"},
                                                           {TEXTURE_KEY, 0, "Map\\Rex.bmp"},
                                                           {OWN_TEXTURE_KEY, 0, "Map\\Own.bmp"},
                                                           {EMPTY_KEY, 0, ""}};
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);

    formats::SValueTable table;
    table.vecStrings = {{"Set", 1}, {"Mesh", 1}};
    table.vecValues = {{0, 0, std::string("unused")}, {1, 0, std::string("raptora")}, {0, 0, formats::ValueGroup{1}}};
    return {std::move(*container), std::move(vecPlacements), std::move(table)};
}

float LargestX(const amber::SLevelModel& model)
{
    float flLargest = 0.0F;
    for (const amber::SMeshVertex& vertex : model.mesh.vecVertices)
    {
        flLargest = std::max(flLargest, vertex.position.flX);
    }
    return flLargest;
}

} // namespace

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

TEST_CASE("a model without textures takes those of the model that Mesh names")
{
    const SCopies copies = MakeCopies();
    const auto templates = amber::toolkit::FindModelTemplates(copies.container, copies.vecPlacements, copies.table);
    CHECK(templates.size() == 3);
    CHECK_FALSE(templates.contains(TEMPLATE));
    CHECK(templates.at(COPY) == TEMPLATE);

    // One object alone, with and without its template.
    const amber::formats::SContainerEntry* pCopy = copies.container.FindById(COPY);
    const amber::formats::SContainerEntry* pTemplate = copies.container.FindById(TEMPLATE);
    REQUIRE(pCopy != nullptr);
    REQUIRE(pTemplate != nullptr);
    const auto single = amber::ReadLevelModel(copies.container, *pCopy, nullptr, pTemplate);
    REQUIRE(single.has_value());
    CHECK(single->strTemplate == "RaptorA");
    CHECK(single->vecSlots[0].bNamesTexture);
    const auto untextured = amber::ReadLevelModel(copies.container, *pCopy, nullptr);
    REQUIRE(untextured.has_value());
    CHECK(untextured->strTemplate.empty());
    CHECK_FALSE(untextured->vecSlots[0].bNamesTexture);

    const auto level = amber::BuildLevel(copies.container, copies.vecPlacements, &copies.table, nullptr);
    REQUIRE(level.has_value());
    REQUIRE(level->vecModels.size() == 4);
    REQUIRE(level->vecPlacements.size() == 4);
    const auto ModelOf = [&](std::size_t uPlacement) -> const amber::SLevelModel&
    { return level->vecModels[level->vecPlacements[uPlacement].uModel]; };
    const auto FirstU = [](const amber::SLevelModel& model)
    { return model.mesh.vecVertices.front().textureCoordinate.flX; };

    // The copy keeps its name and its points, with the coordinates of the
    // template.
    const amber::SLevelModel& copy = ModelOf(1);
    CHECK(copy.strName == "RaptorA-00");
    REQUIRE(copy.vecSlots.size() == 1);
    CHECK(copy.vecSlots[0].bNamesTexture);
    CHECK(LargestX(copy) == doctest::Approx(3.0F));
    CHECK(FirstU(copy) == doctest::Approx(FirstU(ModelOf(0))));

    // Other triangles: the whole mesh of the template.
    const amber::SLevelModel& other = ModelOf(2);
    CHECK(other.strName == "RaptorA-01");
    CHECK(other.vecSlots[0].bNamesTexture);
    CHECK(LargestX(other) == doctest::Approx(1.0F));

    // Its own texture stays.
    const amber::SLevelModel& own = ModelOf(3);
    CHECK(own.vecSlots[0].bNamesTexture);
    CHECK(own.strTemplate.empty());
    CHECK(FirstU(own) != doctest::Approx(FirstU(copy)));

    // Without properties nothing names a template.
    const auto plain = amber::BuildLevel(copies.container, copies.vecPlacements, nullptr, nullptr);
    REQUIRE(plain.has_value());
    CHECK_FALSE(plain->vecModels[plain->vecPlacements[1].uModel].vecSlots[0].bNamesTexture);
}
