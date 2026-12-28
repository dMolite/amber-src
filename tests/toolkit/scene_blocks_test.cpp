/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_blocks_test.cpp
 * Purpose: Tests of naming the blocks of a scene by the placements of its level
 *          and of reading a block by its kind.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/crc32.hpp"
#include "support/byte_builder.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/scene_blocks.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

using Bytes = std::vector<std::uint8_t>;

constexpr std::uint32_t ANNE_KEY = 1;
constexpr std::uint32_t DOOR_KEY = 2;
constexpr std::uint32_t ROCK_KEY = 3;
constexpr std::uint32_t GUN_KEY = 4;

formats::SValue Text(std::uint32_t uName, const std::string& strText)
{
    return {uName, 0, strText};
}

formats::SValue Group(std::uint32_t uName, formats::ValueGroup members)
{
    return {uName, 0, std::move(members)};
}

// Anne, an animal with a foot; a door trigger with an expression whose action
// has the type 22; a rock without properties; a gun.
formats::SValueTable MakeTable()
{
    formats::SValueTable table;
    for (const char* szText : {"Class", "FireExpression", "Action1", "ActionType", "Foot", "Set"})
    {
        table.vecStrings.push_back({szText, 1});
    }
    table.vecValues = {
        Text(5, "unused"),
        Text(0, "CAnimal"),
        Text(4, "$AnneFoot"),
        Group(5, {1, 2}),
        Text(0, "CLocationTrigger"),
        Text(1, "Anne"),
        {3, 0, std::int32_t{22}},
        Group(2, {6}),
        Group(5, {4, 5, 7}),
        Text(0, "CGun"),
        Group(5, {9}),
    };
    return table;
}

formats::SRegion MakeRegion()
{
    formats::SRegion region;
    for (const auto& [uKey, uSet] : {std::pair{ANNE_KEY, 3U}, {DOOR_KEY, 8U}, {ROCK_KEY, 0U}, {GUN_KEY, 10U}})
    {
        region.vecPlacements.push_back({0x80000010, uKey, {}, {}, 1.0F, uSet});
    }
    // A placement whose name is missing is left out.
    region.vecPlacements.push_back({0x80000010, 99, {}, {}, 1.0F, 0});
    return region;
}

formats::CContainer MakeContainer(const std::vector<std::pair<std::uint32_t, std::size_t>>& vecBlocks,
                                  const std::vector<formats::SContainerName>& vecNames)
{
    std::vector<formats::SContainerBlock> vecContainerBlocks;
    for (const auto& [uId, uSize] : vecBlocks)
    {
        vecContainerBlocks.push_back({0, 0, uId, Bytes(uSize, 0)});
    }
    std::string strError;
    auto data = formats::BuildContainer(vecContainerBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);
    return std::move(*container);
}

formats::CContainer MakeLevel()
{
    return MakeContainer(
        {{0x80000010, 4}},
        {{ANNE_KEY, 0, "Anne"}, {DOOR_KEY, 0, "TrigDoor"}, {ROCK_KEY, 0, "Rock"}, {GUN_KEY, 0, "Gun"}});
}

toolkit::SScenePlacements MakePlacements()
{
    const formats::CContainer level = MakeLevel();
    return toolkit::CollectScenePlacements(level, MakeRegion(), MakeTable());
}

std::uint32_t Crc(const std::string& strText)
{
    return formats::Crc32OfText(strText);
}

// The scene: number and size of every block, entry IDs from 0x80000001 on.
struct SSceneData
{
    formats::CContainer container;
    formats::SScene scene;
};

SSceneData MakeScene(const std::vector<std::pair<std::uint32_t, std::size_t>>& vecBlocks)
{
    std::vector<std::pair<std::uint32_t, std::size_t>> vecEntries;
    formats::SScene scene;
    scene.header.uVersion = formats::SCENE_VERSION_NEW;
    std::uint32_t uEntryId = 0x80000001;
    for (const auto& [uNumber, uSize] : vecBlocks)
    {
        vecEntries.emplace_back(uEntryId, uSize);
        scene.vecBlocks.push_back({uNumber, uEntryId});
        ++uEntryId;
    }
    return {MakeContainer(vecEntries, {}), std::move(scene)};
}

} // namespace

TEST_CASE("placements of the level give class, trigger layout and parts")
{
    const toolkit::SScenePlacements placements = MakePlacements();
    REQUIRE(placements.placements.size() == 4);

    const toolkit::SScenePlacement& anne = placements.placements.at(Crc("Anne"));
    CHECK(anne.strName == "Anne");
    CHECK(anne.strClass == "CAnimal");
    CHECK_FALSE(anne.bFireExpression);

    const toolkit::SScenePlacement& door = placements.placements.at(Crc("TrigDoor"));
    CHECK(door.strClass == "CLocationTrigger");
    CHECK(door.bFireExpression);
    CHECK(door.bActionTail);

    CHECK(placements.placements.at(Crc("Rock")).strClass.empty());
    REQUIRE(placements.parts.size() == 1);
    CHECK(placements.parts.at(Crc("$AnneFoot+Anne")) == "$AnneFoot+Anne");
}

TEST_CASE("scene blocks are named by placements, parts and the level")
{
    const toolkit::SScenePlacements placements = MakePlacements();
    const SSceneData data = MakeScene({
        {Crc("Player"), 1368},
        {Crc("AI System"), 68},
        {Crc("Terrain"), 72},
        {Crc("Audio Daemon"), 36},
        {formats::CAMERA_BLOCK_NUMBER, 124},
        {Crc("Rock"), 36},
        {Crc("Anne"), 2000},
        {Crc("TrigDoor"), 200},
        {Crc("Gun"), 44},
        {Crc("$AnneFoot+Anne"), 36},
        {0x12345678, 36},
        {0x12345679, 40},
    });
    const auto vecInfos = toolkit::NameSceneBlocks(data.container, data.scene, &placements);
    REQUIRE(vecInfos.size() == 12);

    const auto Describe = [](const toolkit::SSceneBlockInfo& info)
    { return info.strName + "|" + std::string(toolkit::SceneBlockKindName(info.kind)); };
    CHECK(Describe(vecInfos[0]) == "Player|player");
    CHECK(Describe(vecInfos[1]) == "AI System|AI system");
    CHECK(Describe(vecInfos[2]) == "Terrain|terrain");
    CHECK(Describe(vecInfos[3]) == "Audio Daemon|not understood");
    CHECK(vecInfos[3].nameSource == toolkit::ESceneName::LEVEL);
    CHECK(Describe(vecInfos[4]) == "|camera");
    CHECK(Describe(vecInfos[5]) == "Rock|transform");
    CHECK(vecInfos[5].nameSource == toolkit::ESceneName::PLACEMENT);
    CHECK(Describe(vecInfos[6]) == "Anne|animal");
    CHECK(vecInfos[6].strClass == "CAnimal");
    CHECK(Describe(vecInfos[7]) == "TrigDoor|trigger");
    REQUIRE(vecInfos[7].triggerLayout.has_value());
    CHECK(vecInfos[7].triggerLayout->bFireExpression);
    CHECK(vecInfos[7].triggerLayout->bActionTail);
    CHECK(Describe(vecInfos[8]) == "Gun|gun");
    CHECK(Describe(vecInfos[9]) == "$AnneFoot+Anne|transform");
    CHECK(vecInfos[9].nameSource == toolkit::ESceneName::PART);
    CHECK(Describe(vecInfos[10]) == "|transform");
    CHECK(vecInfos[10].nameSource == toolkit::ESceneName::UNKNOWN);
    CHECK(Describe(vecInfos[11]) == "|not understood");

    const auto leafIds = toolkit::SceneLeafIds(data.scene, placements);
    CHECK(leafIds.contains(Crc("Rock")));
    CHECK(leafIds.contains(0x12345679));
    CHECK(leafIds.size() == 12);
}

TEST_CASE("without the level only the blocks of the level and the camera are named")
{
    const SSceneData data =
        MakeScene({{Crc("Terrain"), 72}, {formats::CAMERA_BLOCK_NUMBER, 124}, {Crc("Rock"), 36}, {Crc("Anne"), 2000}});
    const auto vecInfos = toolkit::NameSceneBlocks(data.container, data.scene, nullptr);
    REQUIRE(vecInfos.size() == 4);
    CHECK(vecInfos[0].kind == toolkit::ESceneBlockKind::TERRAIN);
    CHECK(vecInfos[1].kind == toolkit::ESceneBlockKind::CAMERA);
    CHECK(vecInfos[2].kind == toolkit::ESceneBlockKind::TRANSFORM);
    CHECK(vecInfos[2].strName.empty());
    CHECK(vecInfos[3].kind == toolkit::ESceneBlockKind::OTHER);
}

TEST_CASE("a scene block is read by its kind")
{
    toolkit::SSceneBlockInfo info;
    info.kind = toolkit::ESceneBlockKind::TRANSFORM;
    Bytes vecTransform;
    amber::tests::AppendFloats(vecTransform, {1.0F, 2.0F, 3.0F, 1.0F, 0.0F, 0.0F, 0.0F, 2.0F});
    amber::tests::AppendU32(vecTransform, 0x2530);
    std::string strError;
    const auto transform = toolkit::ParseSceneBlock(vecTransform, formats::SCENE_VERSION_NEW, info, strError);
    REQUIRE_MESSAGE(transform.has_value(), strError);
    REQUIRE(std::holds_alternative<formats::STransform>(*transform));
    CHECK(std::get<formats::STransform>(*transform).flScale == doctest::Approx(2.0F));

    info.kind = toolkit::ESceneBlockKind::GUN;
    CHECK_FALSE(toolkit::ParseSceneBlock(vecTransform, formats::SCENE_VERSION_NEW, info, strError));

    info.kind = toolkit::ESceneBlockKind::TRIGGER;
    CHECK_FALSE(toolkit::ParseSceneBlock(vecTransform, formats::SCENE_VERSION_NEW, info, strError));
    CHECK(strError == "the layout of the trigger is not known");

    info.kind = toolkit::ESceneBlockKind::OTHER;
    const auto other = toolkit::ParseSceneBlock(vecTransform, formats::SCENE_VERSION_NEW, info, strError);
    REQUIRE(other.has_value());
    CHECK(std::holds_alternative<std::monostate>(*other));
}

TEST_CASE("the level file of a scene lies next to it")
{
    const amber::tests::CTemporaryFolder folder("scene_level");
    amber::tests::WriteText(folder.Get() / "AS.GRF", "level");
    std::string strError;
    const auto found = toolkit::FindSceneLevel(folder.Get() / "as.scn", "M:\\Island\\as.grf", strError);
    REQUIRE_MESSAGE(found.has_value(), strError);
    CHECK(found->filename() == "AS.GRF");

    CHECK_FALSE(toolkit::FindSceneLevel(folder.Get() / "be.scn", "M:\\Island\\be.grf", strError));
    CHECK(strError == "'be.grf' is not next to the scene file");
}

TEST_CASE("the fire counts of the triggers come from their scene blocks")
{
    const toolkit::SScenePlacements placements = MakePlacements();
    // 64 bytes of the expression, 28 common ones, 72 of the class and 4 of the
    // action.
    const SSceneData data = MakeScene({{Crc("Rock"), 36}, {Crc("TrigDoor"), 168}});
    const auto vecInfos = toolkit::NameSceneBlocks(data.container, data.scene, &placements);
    const auto counts = toolkit::ReadFireCounts(data.container, vecInfos, formats::SCENE_VERSION_NEW);
    REQUIRE(counts.size() == 1);
    CHECK(counts.at(Crc("TrigDoor")) == 0);

    const SSceneData broken = MakeScene({{Crc("TrigDoor"), 100}});
    CHECK(toolkit::ReadFireCounts(broken.container,
                                  toolkit::NameSceneBlocks(broken.container, broken.scene, &placements),
                                  formats::SCENE_VERSION_NEW)
              .empty());
}

TEST_CASE("the fire counts of a level need the scene file beside it")
{
    const amber::tests::CTemporaryFolder folder("fire_counts");
    std::string strError;
    CHECK_FALSE(toolkit::ReadLevelFireCounts(folder.Get() / "as.grf", MakeLevel(), strError));
    CHECK(strError == "'as.scn' is not next to the level file");

    // Found whatever its case, but no scene.
    amber::tests::WriteText(folder.Get() / "AS.SCN", "nothing");
    strError.clear();
    CHECK_FALSE(toolkit::ReadLevelFireCounts(folder.Get() / "as.grf", MakeLevel(), strError));
    CHECK_FALSE(strError.empty());
    CHECK(strError != "'as.scn' is not next to the level file");
}
