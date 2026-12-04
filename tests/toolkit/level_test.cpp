/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_test.cpp
 * Purpose: Tests of reading objects, materials and texture names from a small
 *          synthetic container, and of the PNG files of textures.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/texture.hpp"
#include "support/byte_builder.hpp"
#include "toolkit/level.hpp"
#include "toolkit/png.hpp"
#include "toolkit/textures.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

using amber::tests::AppendU32;
namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

constexpr std::uint32_t OBJECT_ID = 1;
constexpr std::uint32_t GEOMETRY_ID = 2;
constexpr std::uint32_t MATERIAL_ID = 3;
constexpr std::uint32_t BROKEN_OBJECT_ID = 4;
constexpr std::uint32_t TEXTURE_KEY = 100;

std::vector<std::uint8_t> Words(std::initializer_list<std::uint32_t> values)
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : values)
    {
        AppendU32(vecData, uValue);
    }
    return vecData;
}

void AppendVector(std::vector<std::uint8_t>& vecData, float flX, float flY, float flZ)
{
    for (const float flValue : {flX, flY, flZ})
    {
        AppendU32(vecData, std::bit_cast<std::uint32_t>(flValue));
    }
}

// The same triangle as in triangle_model_test.cpp.
std::vector<std::uint8_t> MakeTriangle()
{
    auto vecData = Words({1U, 2U, 3U, 3U, 1U, 3U, 1U, 128U, 128U, 129U});
    AppendVector(vecData, 0.0F, 0.0F, 0.0F);
    AppendVector(vecData, 1.0F, 0.0F, 0.0F);
    AppendVector(vecData, 0.0F, 1.0F, 0.0F);
    for (const std::uint32_t uIndex : {0U, 1U, 2U})
    {
        AppendU32(vecData, uIndex);
    }
    AppendVector(vecData, 0.0F, 0.0F, 1.0F);
    AppendVector(vecData, 1.0F, 0.0F, 0.0F);
    AppendVector(vecData, 0.0F, 0.0F, 0.0F);
    AppendVector(vecData, 0.0F, 1.0F, 0.0F);
    AppendVector(vecData, 7.0F, 8.0F, 9.0F);
    return vecData;
}

// An object with a triangle model, one whose geometry ID names the material,
// and a material with one slot that names a texture.
formats::CContainer MakeLevel()
{
    std::vector<std::uint8_t> vecMaterial = Words({1U, TEXTURE_KEY, 0U, 0U, 10U, 20U, 30U});
    vecMaterial.resize(vecMaterial.size() + 20);
    const std::vector<formats::SContainerBlock> vecBlocks = {
        {5, static_cast<std::uint32_t>(formats::EBlockType::OBJECT), OBJECT_ID,
         Words({5U, GEOMETRY_ID, 0U, 0U, 0U, 0U, 0U})},
        {6, static_cast<std::uint32_t>(formats::EBlockType::GEOMETRY), GEOMETRY_ID, MakeTriangle()},
        {7, static_cast<std::uint32_t>(formats::EBlockType::MATERIAL), MATERIAL_ID, vecMaterial},
        {8, static_cast<std::uint32_t>(formats::EBlockType::OBJECT), BROKEN_OBJECT_ID,
         Words({8U, MATERIAL_ID, 0U, 0U, 0U, 0U, 0U})},
    };
    const std::vector<formats::SContainerName> vecNames = {{5, 0, "Rock01"}, {TEXTURE_KEY, 0, "Map\\as\\Rock.bmp"}};
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);
    return std::move(*container);
}

} // namespace

TEST_CASE("object model is read through its geometry block")
{
    const formats::CContainer container = MakeLevel();
    const formats::SContainerEntry* pObject = container.FindById(OBJECT_ID);
    REQUIRE(pObject != nullptr);
    const auto model = toolkit::ReadObjectModel(container, *pObject);
    REQUIRE(model.has_value());
    CHECK_FALSE(model->polygons.has_value());
    REQUIRE(model->triangles.has_value());
    CHECK(model->triangles->vecPoints.size() == 3);
    CHECK_FALSE(model->mapping.has_value());

    // A geometry ID that names a block of another type gives no model.
    const formats::SContainerEntry* pBroken = container.FindById(BROKEN_OBJECT_ID);
    REQUIRE(pBroken != nullptr);
    CHECK_FALSE(toolkit::ReadObjectModel(container, *pBroken).has_value());
}

TEST_CASE("materials are only read from material blocks")
{
    const formats::CContainer container = MakeLevel();
    const auto material = toolkit::ReadMaterial(container, MATERIAL_ID);
    REQUIRE(material.has_value());
    REQUIRE(material->vecSlots.size() == 1);
    CHECK(material->vecSlots[0].uColour[2] == 30);
    CHECK_FALSE(toolkit::ReadMaterial(container, GEOMETRY_ID).has_value());
    CHECK(toolkit::FindBlock(container, GEOMETRY_ID, formats::EBlockType::MATERIAL) == nullptr);
}

TEST_CASE("texture slots of the materials and their plain names")
{
    const auto vecSlots = toolkit::CollectTextureSlots(MakeLevel());
    REQUIRE(vecSlots.size() == 1);
    CHECK(vecSlots[0].strFirst == "Map\\as\\Rock.bmp");
    CHECK(vecSlots[0].strThird.empty());

    const std::vector<toolkit::STextureSlot> vecMixed = {{"A.bmp", ""}, {"B.bmp", "B_bump.bmp"}, {"C.bmp", ""}};
    CHECK(toolkit::PlainTextureNames(vecMixed) == std::vector<std::string>{"A.bmp", "C.bmp"});
}

TEST_CASE("bump maps are listed by the first name in lower case")
{
    const std::vector<toolkit::STextureSlot> vecSlots = {{"Map\\Rex.BMP", "Map\\Rex_b.bmp"},
                                                         {"Map\\Leaf.bmp", ""},
                                                         {"map\\rex.bmp", "Map\\Rex_b.bmp"},
                                                         {"MAP\\REX.bmp", "Map\\Rex_c.bmp"},
                                                         {"Map\\Stone.bmp", "Stone_b.bmp"}};

    const auto bumpMaps = toolkit::BumpMapsByFirstName(vecSlots);
    // A name without a bump map is not listed, and each bump map only once.
    REQUIRE(bumpMaps.size() == 2);
    CHECK(bumpMaps.at("map\\rex.bmp") == std::vector<std::string>{"Map\\Rex_b.bmp", "Map\\Rex_c.bmp"});
    CHECK(bumpMaps.at("map\\stone.bmp") == std::vector<std::string>{"Stone_b.bmp"});
    CHECK(toolkit::BumpMapsByFirstName({}).empty());
}

TEST_CASE("textures are named through every suffix")
{
    constexpr std::uint32_t START = 0x1234;
    const std::vector<toolkit::STextureSlot> vecSlots = {{"A.bmp", ""}, {"B.bmp", "B_bump.bmp"}};
    const std::vector<float> vecDiffuse = {0.5F};
    const std::uint32_t uIdA = formats::ComputeTextureId("A.bmp", "", 0.5F, START);
    const std::uint32_t uIdB = formats::ComputeTextureId("B.bmp", "B_bump.bmp", 0.0F, START);
    const std::unordered_set<std::uint32_t> ids = {uIdA, uIdB, 0xDEADBEEF};

    const auto names = toolkit::NameTextures(vecSlots, vecDiffuse, ids, START);
    REQUIRE(names.size() == 2);
    CHECK(names.at(uIdA) == "A.bmp");
    CHECK(names.at(uIdB) == "B.bmp");
}

TEST_CASE("texture PNG starts with the last row of the game")
{
    formats::SImage image;
    image.uWidth = 1;
    image.uHeight = 2;
    const std::vector<std::uint8_t> vecBottomUp = {1, 2, 3, 4, 5, 6, 7, 8};
    const std::vector<std::uint8_t> vecTopDown = {5, 6, 7, 8, 1, 2, 3, 4};
    CHECK(toolkit::TextureToPng(image, vecBottomUp) == toolkit::BuildPng(1, 2, vecTopDown));
    CHECK_FALSE(toolkit::TextureToPng(image, std::vector<std::uint8_t>(4)).has_value());
}
