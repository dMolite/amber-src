/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_test.cpp
 * Purpose: Tests of reading objects, materials and texture names from a small
 *          synthetic container, of finding the object of a block and the
 *          texture of a slot, of lighting a texture through its relief and
 *          of the PNG files of textures.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/texture.hpp"
#include "support/byte_builder.hpp"
#include "support/object_container.hpp"
#include "support/temporary_folder.hpp"
#include "support/texture_directory.hpp"
#include "support/triangle_block.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/png.hpp"
#include "toolkit/textures.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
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

// An object with a triangle model, one whose geometry ID names the material,
// and a material with one slot that names a texture.
formats::CContainer MakeLevel()
{
    std::vector<std::uint8_t> vecMaterial = Words({1U, TEXTURE_KEY, 0U, 0U, 10U, 20U, 30U});
    vecMaterial.resize(vecMaterial.size() + 20);
    const std::vector<formats::SContainerBlock> vecBlocks = {
        {5, static_cast<std::uint32_t>(formats::EBlockType::OBJECT), OBJECT_ID,
         Words({5U, GEOMETRY_ID, 0U, 0U, 0U, 0U, 0U})},
        {6, static_cast<std::uint32_t>(formats::EBlockType::GEOMETRY), GEOMETRY_ID, amber::tests::MakeTriangleBlock()},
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

TEST_CASE("the object of a geometry, mapping or material is found")
{
    using SIds = amber::tests::SObjectContainerIds;
    const formats::CContainer container = amber::tests::MakeObjectContainer();
    const auto ObjectOf = [&container](std::uint32_t uId)
    {
        const formats::SContainerEntry* pEntry = container.FindById(uId);
        REQUIRE(pEntry != nullptr);
        const formats::SContainerEntry* pObject = toolkit::FindModelObject(container, *pEntry);
        return pObject != nullptr ? pObject->uId : 0U;
    };
    CHECK(ObjectOf(SIds::OBJECT) == SIds::OBJECT);
    CHECK(ObjectOf(SIds::GEOMETRY) == SIds::OBJECT);
    CHECK(ObjectOf(SIds::MAPPING) == SIds::OBJECT);
    CHECK(ObjectOf(SIds::MATERIAL) == SIds::OBJECT);
    CHECK(ObjectOf(SIds::LONE_MATERIAL) == 0U);
}

TEST_CASE("materials are only read from material blocks")
{
    const formats::CContainer container = MakeLevel();
    const auto material = toolkit::ReadMaterial(container, MATERIAL_ID);
    REQUIRE(material.has_value());
    REQUIRE(material->vecSlots.size() == 1);
    CHECK(material->vecSlots[0].uColor[2] == 30);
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

TEST_CASE("the texture of a slot is found through its suffixes and bump maps")
{
    constexpr std::uint32_t START = 0x1234;
    // Leaf has a texture only with the bump map another slot combines it with.
    const std::vector<toolkit::STextureSlot> vecSlots = {
        {"Rock.bmp", ""}, {"Leaf.bmp", "Leaf_b.bmp"}, {"leaf.bmp", ""}, {"Bark.bmp", "Bark_b.bmp"}};
    const std::uint32_t uRock = formats::ComputeTextureId("Rock.bmp", "", 0.5F, START);
    const std::uint32_t uRockPlain = formats::ComputeTextureId("Rock.bmp", "", 1.0F, START);
    const std::uint32_t uLeaf = formats::ComputeTextureId("Leaf.bmp", "Leaf_b.bmp", 0.0F, START);
    const toolkit::CTextureFinder finder({uRock, uRockPlain, uLeaf}, START, vecSlots, {0.5F});

    // The suffixes of the placement come first, then 1.0 and 0.0.
    CHECK(finder.Find("Rock.bmp", "", std::vector<float>{0.5F}) == uRock);
    CHECK(finder.Find("Rock.bmp", "", std::vector<float>{}) == uRockPlain);
    CHECK(finder.FindInLevel("Rock.bmp", "") == uRock);
    // Without a texture of its own the slot takes the one with the bump map.
    CHECK(finder.Find("Leaf.bmp", "", std::vector<float>{}) == uLeaf);
    // A slot with a bump map is not given another one.
    CHECK_FALSE(finder.Find("Bark.bmp", "Bark_b.bmp", std::vector<float>{}).has_value());
    CHECK_FALSE(finder.FindInLevel("", "").has_value());
    CHECK_FALSE(finder.FindInLevel("Stone.bmp", "").has_value());
}

TEST_CASE("a texture is lit through its relief")
{
    formats::SImage image;
    image.uWidth = 2;
    image.uHeight = 1;
    image.vecRgba = {200, 100, 40, 255, 200, 100, 40, 7};
    // A flat texel and one turned fully towards x.
    image.vecNormals = {128, 128, 255, 255, 255, 128, 128, 255};

    // Light from the front: the flat texel keeps its color, the turned one gets
    // the ambient part only.
    CHECK(toolkit::LightTexture(image, {0.0F, 0.0F, 2.0F}) ==
          std::vector<std::uint8_t>{200, 100, 40, 255, 50, 25, 10, 7});
    // Light from x: the other way round. A light behind the surface counts
    // like its mirror image.
    CHECK(toolkit::LightTexture(image, {1.0F, 0.0F, 0.0F}) ==
          std::vector<std::uint8_t>{50, 25, 10, 255, 200, 100, 40, 7});
    CHECK(toolkit::LightTexture(image, {0.0F, 0.0F, -1.0F}) == toolkit::LightTexture(image, {0.0F, 0.0F, 1.0F}));

    // Without relief the whole texture is lit like the surface.
    image.vecNormals.clear();
    CHECK(toolkit::LightTexture(image, {1.0F, 0.0F, 0.0F}) ==
          std::vector<std::uint8_t>{50, 25, 10, 255, 50, 25, 10, 7});
}

TEST_CASE("the texture list tells why its textures have no names")
{
    toolkit::STextureFiles files;
    files.directory.vecRecords = {{0, 8, 8, 8, 8, 0, 0, 0x1111, 0}, {0, 8, 8, 8, 8, 0, 0, 0x2222, 0}};

    const auto none = toolkit::ListLevelTextures(files, {}, {});
    CHECK(none.eMatch == toolkit::ETextureMatch::NO_MATERIALS);
    CHECK(none.vecTextures.size() == 2);
    CHECK(none.uNamed == 0);

    const std::vector<toolkit::STextureSlot> vecSlots = {{"Rock.bmp", ""}};
    const auto other = toolkit::ListLevelTextures(files, vecSlots, {});
    CHECK(other.eMatch == toolkit::ETextureMatch::NOT_MATCHED);
    CHECK_FALSE(other.startValue.has_value());
}

TEST_CASE("a texture of the level is found by its ID")
{
    toolkit::STextureFiles files;
    files.directory.vecRecords = {{0, 8, 8, 8, 8, 0, 0, 0x1111, 0}, {0, 8, 8, 8, 8, 0, 0, 0x2222, 0}};
    const auto upTextures = toolkit::MatchLevelTextures(std::move(files), MakeLevel());

    const toolkit::SLevelTexture* pTexture = toolkit::FindLevelTexture(*upTextures, 0x2222);
    REQUIRE(pTexture != nullptr);
    CHECK(pTexture->pRecord->uTextureId == 0x2222);
    CHECK(toolkit::FindLevelTexture(*upTextures, 0x3333) == nullptr);

    std::string strError;
    CHECK_FALSE(toolkit::DecodeLevelTexture(*upTextures, 0x3333, strError).has_value());
    CHECK_FALSE(strError.empty());
}

TEST_CASE("the level beside a file and texture files chosen by their directory")
{
    const amber::tests::CTemporaryFolder temporary("level_beside");
    const std::filesystem::path& folder = temporary.Get();
    amber::tests::WriteText(folder / "AS.GRF", "");
    amber::tests::WriteText(folder / "as.scn", "");
    amber::tests::WriteText(folder / "other.scn", "");
    amber::tests::WriteText(folder / "lonely.pid", "");

    const auto level = toolkit::FindLevelBeside(folder / "as.scn");
    REQUIRE(level.has_value());
    CHECK(level->filename() == "AS.GRF");
    // The level itself and a file without a level of its name have none.
    CHECK_FALSE(toolkit::FindLevelBeside(folder / "AS.GRF").has_value());
    CHECK_FALSE(toolkit::FindLevelBeside(folder / "other.scn").has_value());

    std::string strError;
    CHECK_FALSE(toolkit::LoadTextureFilesFrom(folder / "lonely.pid", strError).has_value());
    CHECK(strError.find("lonely.spz") != std::string::npos);
    CHECK(strError.find("lonely.swp") != std::string::npos);
}

TEST_CASE("texture pixels come unpacked from a .swp without a .spz")
{
    const amber::tests::CTemporaryFolder temporary("texture_swp");
    const std::filesystem::path& folder = temporary.Get();
    const std::vector<std::uint8_t> vecDirectory = amber::tests::MakeTextureDirectory();
    amber::tests::WriteText(folder / "as-130.pid", std::string(vecDirectory.begin(), vecDirectory.end()));
    amber::tests::WriteText(folder / "AS-130.SWP", "abcd");
    amber::tests::WriteText(folder / "as.grf", "");

    std::string strError;
    const auto unpacked = toolkit::LoadTextureFiles(folder / "as.grf", strError);
    REQUIRE_MESSAGE(unpacked.has_value(), strError);
    CHECK(std::string(unpacked->vecPixels.begin(), unpacked->vecPixels.end()) == "abcd");
    CHECK(unpacked->strPixelFile == "AS-130.SWP");
    CHECK_FALSE(unpacked->bPacked);

    // The .spz the game ships comes first: three literals and a match.
    std::vector<std::uint8_t> vecPacked;
    AppendU32(vecPacked, 6);
    vecPacked.insert(vecPacked.end(), {0x07, 'x', 'y', 'z', 0xEE, 0xF0});
    amber::tests::WriteText(folder / "as-130.spz", std::string(vecPacked.begin(), vecPacked.end()));
    const auto packed = toolkit::LoadTextureFilesFrom(folder / "as-130.pid", strError);
    REQUIRE_MESSAGE(packed.has_value(), strError);
    CHECK(std::string(packed->vecPixels.begin(), packed->vecPixels.end()) == "xyzxyz");
    CHECK(packed->strPixelFile == "as-130.spz");
    CHECK(packed->bPacked);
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

TEST_CASE("a level is found by its path or by its name in the game folder")
{
    const amber::tests::CTemporaryFolder temporary("find_level");
    const std::filesystem::path folder = temporary.Get();
    amber::tests::WriteText(folder / "AS.GRF", "");
    amber::tests::WriteText(folder / "be.grf", "");
    amber::tests::WriteText(folder / "be.scn", "");
    std::string strError;
    REQUIRE(toolkit::CreateFolders(folder / "lab.grf", strError));

    const auto name = [&folder](std::string_view strName)
    {
        const auto file = toolkit::FindLevelFile(strName, folder);
        return file ? toolkit::PathToUtf8(file->filename()) : std::string();
    };
    CHECK(name("as") == "AS.GRF");
    CHECK(name("As.grf") == "AS.GRF");
    CHECK(name("be") == "be.grf");
    // The path needs no game folder.
    CHECK(toolkit::FindLevelFile(toolkit::PathToUtf8(folder / "be.grf"), {}) == folder / "be.grf");
    CHECK(name("jr").empty());
    CHECK(name("").empty());
    // A folder is no level.
    CHECK(name("lab").empty());
    CHECK_FALSE(toolkit::FindLevelFile("amber_no_such_level", {}));

    CHECK(toolkit::ListLevelNames(folder) == std::vector<std::string>{"as", "be"});
}
