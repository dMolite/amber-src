/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_details_test.cpp
 * Purpose: Tests of the fields and tables that the entry details show for the
 *          blocks of a scene file.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/crc32.hpp"
#include "support/byte_builder.hpp"
#include "toolkit/entry_details.hpp"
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

constexpr std::uint32_t HEADER_ID = 0x80000001;
constexpr std::uint32_t HIERARCHY_ID = 0x80000002;
constexpr std::uint32_t PARTITIONS_ID = 0x80000003;
constexpr std::uint32_t ROCK_ID = 0x80000004;
constexpr std::uint32_t GUN_ID = 0x80000005;
constexpr std::uint32_t ODD_ID = 0x80000006;
constexpr std::uint32_t BROKEN_ID = 0x80000007;

const std::uint32_t ROCK = formats::Crc32OfText("Rock");
const std::uint32_t GUN = formats::Crc32OfText("Gun");
constexpr std::uint32_t GROUP = 0x00C0FFEE;

Bytes Transform(std::uint32_t uFlags)
{
    Bytes vecData;
    amber::tests::AppendFloats(vecData, {1.0F, 2.0F, 3.0F, 1.0F, 0.0F, 0.0F, 0.0F, 2.0F});
    amber::tests::AppendU32(vecData, uFlags);
    return vecData;
}

struct SSceneFile
{
    formats::CContainer container;
    toolkit::SSceneIndex index;
};

// A scene with a rock, a gun of 12 shots, a block that is not understood and
// a gun whose block is too short; the hierarchy puts rock and gun in a group.
SSceneFile MakeScene()
{
    Bytes vecGun = Transform(formats::transform_flag::VISIBLE);
    amber::tests::AppendU32(vecGun, 12);
    amber::tests::AppendU32(vecGun, 0);
    const std::vector<formats::SContainerBlock> vecBlocks = {
        {1, 0, HEADER_ID, {0}},
        {2, 0, HIERARCHY_ID, {0}},
        {3, 0, PARTITIONS_ID, {0}},
        {4, 0, ROCK_ID, Transform(formats::transform_flag::VISIBLE | formats::transform_flag::CULLING)},
        {5, 0, GUN_ID, vecGun},
        {6, 0, ODD_ID, Bytes(10, 0)},
        {7, 0, BROKEN_ID, Bytes(12, 0)},
    };
    const std::vector<formats::SContainerName> vecNames = {
        {1, 0, "Header"}, {2, 0, "Hierarchy"}, {3, 0, "Partitions"}, {4, 0, "rock"},
        {5, 0, "gun"},    {6, 0, "odd"},       {7, 0, "broken"},
    };
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);

    toolkit::SSceneIndex index;
    index.scene.header = {formats::SCENE_VERSION_NEW, "M:\\Island\\as.grf"};
    index.scene.vecHierarchy = {{GROUP, 0}, {ROCK, GROUP}, {GUN, GROUP}};
    index.scene.vecPartitions = {{formats::partition_flag::STATIC | 2, {1, 2, 3}, {4, 5, 6}}};
    index.scene.vecBlocks = {{ROCK, ROCK_ID}, {GUN, GUN_ID}, {0x0BADF00D, ODD_ID}, {0x0BADBEEF, BROKEN_ID}};
    index.strLevelError = "'as.grf' is not next to the scene file";
    index.vecGroups = {{formats::ETree::HIERARCHY, GROUP, index.scene.vecPartitions[0]}};
    index.vecBlocks = {
        {{ROCK, ROCK_ID}, "Rock", toolkit::ESceneName::PLACEMENT, "", toolkit::ESceneBlockKind::TRANSFORM, {}},
        {{GUN, GUN_ID}, "Gun", toolkit::ESceneName::PLACEMENT, "CGun", toolkit::ESceneBlockKind::GUN, {}},
        {{0x0BADF00D, ODD_ID}, "", toolkit::ESceneName::UNKNOWN, "", toolkit::ESceneBlockKind::OTHER, {}},
        {{0x0BADBEEF, BROKEN_ID}, "", toolkit::ESceneName::UNKNOWN, "CGun", toolkit::ESceneBlockKind::GUN, {}},
    };
    for (std::size_t uBlock = 0; uBlock < index.vecBlocks.size(); ++uBlock)
    {
        index.byEntry.emplace(index.vecBlocks[uBlock].block.uEntryId, uBlock);
        index.byNumber.emplace(index.vecBlocks[uBlock].block.uNumber, uBlock);
    }
    return {std::move(*container), std::move(index)};
}

toolkit::SEntryDetails Describe(const SSceneFile& file, std::uint32_t uId)
{
    const toolkit::CReferenceIndex references(file.container);
    return toolkit::DescribeEntry(file.container, *file.container.FindById(uId), references, nullptr, &file.index);
}

std::string FieldValue(const toolkit::SEntryDetails& details, const std::string& strLabel)
{
    for (const toolkit::SEntrySection& section : details.vecSections)
    {
        for (const toolkit::SEntryField& field : section.vecFields)
        {
            if (field.strLabel == strLabel)
            {
                return field.strValue;
            }
        }
    }
    return "(missing)";
}

} // namespace

TEST_CASE("the header of a scene names its level file")
{
    const SSceneFile file = MakeScene();
    const toolkit::SEntryDetails details = Describe(file, HEADER_ID);
    CHECK(FieldValue(details, "Version") == "22");
    CHECK(FieldValue(details, "Level file") == "M:\\Island\\as.grf");
    CHECK(FieldValue(details, "Names from") == "none, 'as.grf' is not next to the scene file");
    CHECK(FieldValue(details, "Numbered blocks") == "4");
}

TEST_CASE("a tree lists its nodes with names and links to their blocks")
{
    const SSceneFile file = MakeScene();
    const toolkit::SEntryDetails details = Describe(file, HIERARCHY_ID);
    CHECK(FieldValue(details, "Nodes") == "3");
    CHECK(FieldValue(details, "Groups") == "1");
    REQUIRE(details.vecTables.size() == 1);
    const toolkit::SEntryTable& table = details.vecTables[0];
    REQUIRE(table.GetRowCount() == 3);
    CHECK(table.GetCell(0, 1) == "00C0FFEE");
    CHECK(table.GetCell(0, 2).empty());
    CHECK(table.GetCell(0, 3) == "none");
    CHECK(table.GetCell(1, 2) == "Rock");
    CHECK(table.GetCell(1, 3) == "00C0FFEE");
    CHECK(table.GetCell(2, 2) == "Gun");
    CHECK(table.linkColumn == 1);
    CHECK_FALSE(table.vecTargets[0].has_value());
    CHECK(table.vecTargets[1] == ROCK_ID);
}

TEST_CASE("the boxes of the partitions name their tree, group and flags")
{
    const SSceneFile file = MakeScene();
    const toolkit::SEntryDetails details = Describe(file, PARTITIONS_ID);
    CHECK(FieldValue(details, "Boxes") == "1");
    REQUIRE(details.vecTables.size() == 1);
    const toolkit::SEntryTable& table = details.vecTables[0];
    CHECK(table.GetCell(0, 1) == "Hierarchy");
    CHECK(table.GetCell(0, 2) == "00C0FFEE");
    CHECK(table.GetCell(0, 3) == "00000102 priority 2, static");
    CHECK(table.GetCell(0, 9) == "6");
}

TEST_CASE("a numbered block shows its name, kind and content")
{
    const SSceneFile file = MakeScene();
    const toolkit::SEntryDetails rock = Describe(file, ROCK_ID);
    CHECK(rock.strError.empty());
    CHECK(FieldValue(rock, "Resolved name") == "Rock");
    CHECK(FieldValue(rock, "Resolved from") == "a placement");
    CHECK(FieldValue(rock, "Kind") == "transform");
    CHECK(FieldValue(rock, "Class") == "(missing)");
    CHECK(FieldValue(rock, "Position") == "1, 2, 3");
    CHECK(FieldValue(rock, "Rotation") == "w 1, x 0, y 0, z 0");
    CHECK(FieldValue(rock, "Scale") == "2");
    CHECK(FieldValue(rock, "Flags") == "00000060 visible, culling");

    const toolkit::SEntryDetails gun = Describe(file, GUN_ID);
    CHECK(FieldValue(gun, "Class") == "CGun");
    CHECK(FieldValue(gun, "Ammunition") == "12");

    const toolkit::SEntryDetails odd = Describe(file, ODD_ID);
    CHECK(FieldValue(odd, "Resolved name") == "(not known)");
    CHECK(FieldValue(odd, "Content") == "not understood");

    const toolkit::SEntryDetails broken = Describe(file, BROKEN_ID);
    CHECK_FALSE(broken.strError.empty());
    CHECK(FieldValue(broken, "Kind") == "gun");
}
