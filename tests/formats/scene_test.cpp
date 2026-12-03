/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_test.cpp
 * Purpose: Tests of the scene parsers with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/scene.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <initializer_list>
#include <string>

using namespace amber::formats;
using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

using Bytes = std::vector<std::uint8_t>;

void AppendF32(Bytes& vecData, float flValue)
{
    AppendU32(vecData, std::bit_cast<std::uint32_t>(flValue));
}

void AppendFloats(Bytes& vecData, std::initializer_list<float> flValues)
{
    for (const float flValue : flValues)
    {
        AppendF32(vecData, flValue);
    }
}

void AppendZeros(Bytes& vecData, std::size_t uCount)
{
    vecData.insert(vecData.end(), uCount, std::uint8_t{0});
}

// Position (1, 2, 3), quaternion (1, 0, 0, 0), scale 2, and the flags in version 22.
Bytes MakeTransform(std::uint32_t uVersion)
{
    Bytes vecData;
    AppendFloats(vecData, {1.0F, 2.0F, 3.0F, 1.0F, 0.0F, 0.0F, 0.0F, 2.0F});
    if (uVersion == SCENE_VERSION_NEW)
    {
        AppendU32(vecData, 0x2530);
    }
    return vecData;
}

std::string Error(auto&& Parse)
{
    std::string strError;
    return Parse(strError) ? "" : strError;
}

Bytes MakeHeader(std::uint32_t uVersion)
{
    Bytes vecData;
    AppendU32(vecData, uVersion);
    const std::string strPath = "M:\\Island\\as.grf";
    vecData.insert(vecData.end(), strPath.begin(), strPath.end());
    AppendZeros(vecData, 1348 - vecData.size());
    return vecData;
}

} // namespace

TEST_CASE("scene header gives version and path")
{
    std::string strError;
    const auto header = ParseSceneHeader(MakeHeader(22), strError);
    REQUIRE(header.has_value());
    CHECK(header->uVersion == 22);
    CHECK(header->strLevelPath == "M:\\Island\\as.grf");
    CHECK(ParseSceneHeader(MakeHeader(16), strError)->uVersion == 16);
}

TEST_CASE("scene header rejects damaged data")
{
    CHECK(Error([](std::string& e) { return ParseSceneHeader(Bytes(100), e); }) == "scene header has the wrong size");
    CHECK(Error([](std::string& e) { return ParseSceneHeader(MakeHeader(17), e); }) == "scene version is not known");
    Bytes vecData = MakeHeader(22);
    std::fill(vecData.begin() + 4, vecData.begin() + 4 + 1280, std::uint8_t{'x'});
    CHECK(Error([&](std::string& e) { return ParseSceneHeader(vecData, e); }) == "scene header path is not terminated");
}

TEST_CASE("hierarchy gives the pairs and checks the parents")
{
    Bytes vecData;
    for (const std::uint32_t uValue : {10U, 0U, 11U, 10U, 12U, 10U})
    {
        AppendU32(vecData, uValue);
    }
    std::string strError;
    const auto nodes = ParseHierarchy(vecData, strError);
    REQUIRE(nodes.has_value());
    REQUIRE(nodes->size() == 3);
    CHECK((*nodes)[1].uNodeId == 11);
    CHECK((*nodes)[1].uParentId == 10);

    CHECK(ParseHierarchy(Bytes{}, strError)->empty());
    CHECK(Error([](std::string& e) { return ParseHierarchy(Bytes(7), e); }) == "hierarchy size is not a multiple of 8");

    Bytes vecTwice = vecData;
    SetU32(vecTwice, 8, 10);
    CHECK(Error([&](std::string& e) { return ParseHierarchy(vecTwice, e); }) == "hierarchy has a node ID twice");
    Bytes vecUnknown = vecData;
    SetU32(vecUnknown, 12, 99);
    CHECK(Error([&](std::string& e) { return ParseHierarchy(vecUnknown, e); }) ==
          "hierarchy node has an unknown parent");
}

TEST_CASE("partitions read the boxes of both versions")
{
    Bytes vecNew{1};
    AppendU32(vecNew, 0x1510);
    AppendFloats(vecNew, {1.0F, 2.0F, 3.0F, 0.5F, 0.25F, 0.125F});
    std::string strError;
    const auto partitions = ParsePartitions(vecNew, 22, strError);
    REQUIRE(partitions.has_value());
    REQUIRE(partitions->size() == 1);
    CHECK((*partitions)[0].uFlags == 0x1510);
    CHECK((*partitions)[0].centre.flY == 2.0F);
    CHECK((*partitions)[0].halfSize.flZ == 0.125F);

    Bytes vecOld{1};
    AppendFloats(vecOld, {1.0F, 2.0F, 3.0F, 0.5F, 0.25F, 0.125F});
    const auto old = ParsePartitions(vecOld, 16, strError);
    REQUIRE(old.has_value());
    CHECK((*old)[0].uFlags == 0);
    CHECK((*old)[0].halfSize.flX == 0.5F);

    CHECK(ParsePartitions(Bytes{1}, 22, strError)->empty());
    CHECK(Error([](std::string& e) { return ParsePartitions(Bytes{}, 22, e); }) ==
          "partitions block does not fit its records");
    CHECK(Error([&](std::string& e) { return ParsePartitions(vecNew, 16, e); }) ==
          "partitions block does not fit its records");
    Bytes vecBad = vecNew;
    SetU32(vecBad, 1 + 16, std::bit_cast<std::uint32_t>(-1.0F));
    CHECK(Error([&](std::string& e) { return ParsePartitions(vecBad, 22, e); }) == "partition has an invalid box");
}

TEST_CASE("transform has 36 bytes in version 22 and 32 in version 16")
{
    std::string strError;
    const auto transform = ParseTransformBlock(MakeTransform(22), 22, strError);
    REQUIRE(transform.has_value());
    CHECK(transform->position.flZ == 3.0F);
    CHECK(transform->rotation.flW == 1.0F);
    CHECK(transform->flScale == 2.0F);
    CHECK(transform->uFlags == 0x2530);
    CHECK((transform->uFlags & transform_flag::VISIBLE) != 0);

    const auto old = ParseTransformBlock(MakeTransform(16), 16, strError);
    REQUIRE(old.has_value());
    CHECK(old->uFlags == 0);

    CHECK(Error([&](std::string& e) { return ParseTransformBlock(MakeTransform(16), 22, e); }) ==
          "block does not have the size of a transform");
    Bytes vecBad = MakeTransform(22);
    SetU32(vecBad, 4, 0x7FC00000);
    CHECK(Error([&](std::string& e) { return ParseTransformBlock(vecBad, 22, e); }) ==
          "transform has an invalid value");
}

TEST_CASE("gun block holds the ammunition")
{
    Bytes vecData = MakeTransform(22);
    AppendU32(vecData, 30);
    AppendU32(vecData, 0);
    std::string strError;
    const auto gun = ParseGunBlock(vecData, 22, strError);
    REQUIRE(gun.has_value());
    CHECK(gun->uAmmunition == 30);
    CHECK(gun->transform.flScale == 2.0F);

    SetU32(vecData, 40, 1);
    CHECK(Error([&](std::string& e) { return ParseGunBlock(vecData, 22, e); }) == "gun block does not end in 0");
    CHECK(Error([&](std::string& e) { return ParseGunBlock(MakeTransform(22), 22, e); }) ==
          "gun block has the wrong size");
}

TEST_CASE("attached block has no flags")
{
    Bytes vecData = MakeTransform(16);
    AppendFloats(vecData, {0.5F, 0.0F, -0.5F, 1.0F, 0.0F, 0.0F, 0.0F});
    AppendU32(vecData, 0xCAFEF00D);
    std::string strError;
    const auto block = ParseAttachedBlock(vecData, 22, strError);
    REQUIRE(block.has_value());
    CHECK(block->offset.flZ == -0.5F);
    CHECK(block->offsetRotation.flW == 1.0F);
    CHECK(block->uTargetName == 0xCAFEF00D);
    CHECK(Error([](std::string& e) { return ParseAttachedBlock(Bytes(60), 22, e); }) ==
          "attached block has the wrong size");
}

TEST_CASE("creature block gives head, records and tail")
{
    for (const std::uint32_t uVersion : {22U, 16U})
    {
        Bytes vecData = MakeTransform(uVersion);
        const std::size_t uHead = uVersion == 22 ? 9 : 8;
        for (std::size_t i = 0; i < uHead; ++i)
        {
            AppendF32(vecData, static_cast<float>(i));
        }
        AppendU32(vecData, 2);
        for (std::size_t r = 0; r < 2; ++r)
        {
            AppendFloats(vecData, {1, 0, 0, 0, 1, 0, 0, 0, 1, 0.5F, 0.25F, static_cast<float>(r)});
        }
        AppendZeros(vecData, 20);
        std::string strError;
        const auto block = ParseCreatureBlock(vecData, uVersion, strError);
        REQUIRE(block.has_value());
        CHECK(block->vecHead.size() == uHead);
        CHECK(block->vecHead[2] == 2.0F);
        REQUIRE(block->vecRecords.size() == 2);
        CHECK(block->vecRecords[1].matrix[4] == 1.0F);
        CHECK(block->vecRecords[1].flPosition[2] == 1.0F);
        CHECK(block->vecTail.size() == 20);
    }
    Bytes vecShort = MakeTransform(22);
    AppendZeros(vecShort, 36);
    AppendU32(vecShort, 5);
    CHECK(Error([&](std::string& e) { return ParseCreatureBlock(vecShort, 22, e); }) ==
          "creature block is too small for its records");
}

TEST_CASE("animal action slots are sorted and aligned")
{
    const auto slots = AnimalActionSlots();
    REQUIRE(!slots.empty());
    for (std::size_t i = 0; i < slots.size(); ++i)
    {
        CHECK(slots[i].uTailOffset % 4 == 0);
        CHECK(slots[i].uTailOffset < 868);
        if (i != 0)
        {
            CHECK(slots[i].uTailOffset > slots[i - 1].uTailOffset);
        }
    }
}

TEST_CASE("trigger layout follows the class and the properties")
{
    CHECK(!TriggerLayoutForClass("CAnimal", false, false).has_value());
    CHECK(TriggerLayoutForClass("CLocationTrigger", false, false)->uClassSize == 72);
    CHECK(TriggerLayoutForClass("CTimerTrigger", false, false)->uClassSize == 8);
    CHECK(TriggerLayoutForClass("CStartTrigger", false, false)->uClassSize == 4);
    CHECK(TriggerLayoutForClass("CSequenceTrigger", false, false)->bSequenceWord);
    CHECK(TriggerLayoutForClass("CBooleanTrigger", false, false)->uClassSize == 0);
}

TEST_CASE("trigger block reads all of its parts")
{
    const auto layout = TriggerLayoutForClass("CTimerTrigger", true, true);
    REQUIRE(layout.has_value());
    Bytes vecData;
    for (std::uint32_t i = 0; i < 16; ++i)
    {
        AppendU32(vecData, i < 4 ? 4U : 0U);
    }
    AppendU32(vecData, 0);
    AppendU32(vecData, 1);
    AppendU32(vecData, 0xFFFFFFFF);
    AppendF32(vecData, -1.0F);
    AppendZeros(vecData, 12);
    AppendF32(vecData, 3.5F);
    AppendU32(vecData, 0);
    AppendU32(vecData, 7);
    std::string strError;
    const auto block = ParseTriggerBlock(vecData, *layout, strError);
    REQUIRE(block.has_value());
    CHECK(block->bHasExpression);
    CHECK(block->expression[3] == 4);
    CHECK(block->expression[4] == 0);
    CHECK(block->iFireCount == 1);
    CHECK(block->iMinusOne == -1);
    CHECK(block->flMinusOne == -1.0F);
    REQUIRE(block->vecClassData.size() == 8);
    CHECK(block->uActionTail == 7);

    CHECK(Error([&](std::string& e)
                { return ParseTriggerBlock(Bytes(vecData.begin(), vecData.end() - 4), *layout, e); }) ==
          "trigger block does not have the size of its layout");

    const auto sequence = TriggerLayoutForClass("CSequenceTrigger", false, false);
    Bytes vecSequence;
    AppendU32(vecSequence, 5);
    AppendU32(vecSequence, 0);
    AppendU32(vecSequence, 0xFFFFFFFF);
    AppendU32(vecSequence, 0xFFFFFFFF);
    AppendF32(vecSequence, -1.0F);
    AppendZeros(vecSequence, 12);
    const auto sequenceBlock = ParseTriggerBlock(vecSequence, *sequence, strError);
    REQUIRE(sequenceBlock.has_value());
    CHECK(sequenceBlock->uSequenceWord == 5);
    CHECK(sequenceBlock->iFireCount == -1);
}

TEST_CASE("camera block gives the view")
{
    Bytes vecData;
    for (std::size_t i = 0; i < 31; ++i)
    {
        AppendF32(vecData, static_cast<float>(i));
    }
    std::string strError;
    const auto camera = ParseCameraBlock(vecData, strError);
    REQUIRE(camera.has_value());
    CHECK(camera->position.flZ == 2.0F);
    CHECK(camera->rotation.flW == 3.0F);
    CHECK(camera->flWindowWidth == 9.0F);
    CHECK(camera->flWindowHeight == 10.0F);
    CHECK(camera->flNear == 23.0F);
    CHECK(camera->flFar == 24.0F);
    CHECK(camera->flTanHalfAngle == 27.0F);
    CHECK(camera->flAspect == 28.0F);
    CHECK(camera->flFocalLength == 30.0F);

    CHECK(Error([](std::string& e) { return ParseCameraBlock(Bytes(120), e); }) == "camera block has the wrong size");
    SetU32(vecData, 8, 0x7FC00000);
    CHECK(Error([&](std::string& e) { return ParseCameraBlock(vecData, e); }) == "camera block has an invalid value");
}

TEST_CASE("AI system lists the animals")
{
    Bytes vecData(60);
    AppendU32(vecData, 2);
    AppendU32(vecData, 0xAAAA0001);
    AppendU32(vecData, 0xBBBB0002);
    std::string strError;
    const auto names = ParseAiSystem(vecData, strError);
    REQUIRE(names.has_value());
    REQUIRE(names->size() == 2);
    CHECK((*names)[1] == 0xBBBB0002);
    SetU32(vecData, 60, 3);
    CHECK(Error([&](std::string& e) { return ParseAiSystem(vecData, e); }) ==
          "AI system size does not match its count");
    CHECK(Error([](std::string& e) { return ParseAiSystem(Bytes(10), e); }) == "AI system block is too small");
}

TEST_CASE("terrain settings give the distances")
{
    Bytes vecData(72);
    SetU32(vecData, 4, std::bit_cast<std::uint32_t>(8.0F));
    SetU32(vecData, 8, std::bit_cast<std::uint32_t>(20.0F));
    SetU32(vecData, 40, std::bit_cast<std::uint32_t>(230.0F));
    SetU32(vecData, 44, std::bit_cast<std::uint32_t>(231.0F));
    std::string strError;
    const auto settings = ParseTerrainSettings(vecData, strError);
    REQUIRE(settings.has_value());
    CHECK(settings->flPixelTolerance == 8.0F);
    CHECK(settings->flPixelToleranceFar == 20.0F);
    CHECK(settings->flNoTextureDistance == 230.0F);
    CHECK(settings->flNoDynamicTextureDistance == 231.0F);
    CHECK(Error([](std::string& e) { return ParseTerrainSettings(Bytes(68), e); }) ==
          "terrain settings have the wrong size");
}

TEST_CASE("groups are the nodes with children that are no leaf")
{
    SScene scene{};
    // Root 1 is a group with children 2 (a placement with a child 5) and 3 (a group with child 4).
    scene.vecHierarchy = {{1, 0}, {2, 1}, {3, 1}, {4, 3}, {5, 2}};
    scene.vecTriggerHierarchy = {{20, 0}, {21, 20}};
    scene.vecTerrainHierarchy = {{30, 0}, {31, 30}};
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        SPartition partition{};
        partition.uFlags = i;
        scene.vecPartitions.push_back(partition);
    }
    const std::unordered_set<std::uint32_t> leaves = {2, 4, 5, 21, 31};
    std::string strError;
    const auto groups = FindGroups(scene, leaves, strError);
    REQUIRE(groups.has_value());
    REQUIRE(groups->size() == 4);
    CHECK((*groups)[0].uNodeId == 1);
    CHECK((*groups)[1].uNodeId == 3);
    CHECK((*groups)[2].tree == ETree::TRIGGER);
    CHECK((*groups)[2].partition.uFlags == 2);
    CHECK((*groups)[3].tree == ETree::TERRAIN);

    scene.vecPartitions.pop_back();
    CHECK(Error([&](std::string& e) { return FindGroups(scene, leaves, e); }) ==
          "number of groups differs from the number of partitions");
}
