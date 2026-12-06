/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_details_test.cpp
 * Purpose: Tests of the fields of an entry and of the references between
 *          blocks.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/binary_write.hpp"
#include "formats/container.hpp"
#include "formats/texture.hpp"
#include "support/byte_builder.hpp"
#include "support/triangle_block.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/textures.hpp"

#include <doctest/doctest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace formats = amber::formats;
using amber::toolkit::CReferenceIndex;
using amber::toolkit::CTextureFinder;
using amber::toolkit::DescribeEntry;
using amber::toolkit::SEntryDetails;
using amber::toolkit::SEntryField;
using amber::toolkit::SEntrySection;
using amber::toolkit::SEntryTable;

namespace
{

constexpr auto REGION = static_cast<std::uint32_t>(formats::EBlockType::REGION);
constexpr auto OBJECT = static_cast<std::uint32_t>(formats::EBlockType::OBJECT);
constexpr auto GEOMETRY = static_cast<std::uint32_t>(formats::EBlockType::GEOMETRY);
constexpr auto MAPPING = static_cast<std::uint32_t>(formats::EBlockType::MAPPING);
constexpr auto MATERIAL = static_cast<std::uint32_t>(formats::EBlockType::MATERIAL);

constexpr std::uint32_t REGION_ID = 0x80000001;
constexpr std::uint32_t OBJECT_ID = 0x80000002;
constexpr std::uint32_t GEOMETRY_ID = 0x80000003;
constexpr std::uint32_t MAPPING_ID = 0x80000004;
constexpr std::uint32_t MATERIAL_ID = 0x80000005;
constexpr std::uint32_t LOST_OBJECT_ID = 0x80000006;
constexpr std::uint32_t MISSING_ID = 0x80000099;

constexpr std::uint32_t ROCK_KEY = 10;
constexpr std::uint32_t TEXTURE_KEY = 11;
constexpr std::uint32_t NO_TEXTURE_KEY = 12;

std::vector<std::uint8_t> Words(const std::vector<std::uint32_t>& vecWords)
{
    std::vector<std::uint8_t> data;
    for (const std::uint32_t uWord : vecWords)
    {
        formats::AppendU32(data, uWord);
    }
    return data;
}

// One placement of the object, at the origin with scale 1.
void AddPlacement(std::vector<std::uint32_t>& vecWords, std::uint32_t uObjectId)
{
    const std::vector<std::uint32_t> vecRecord = {
        uObjectId, ROCK_KEY, 0, 0, 0, 0, 0, 0, std::bit_cast<std::uint32_t>(1.0F), 0, 0};
    vecWords.insert(vecWords.end(), vecRecord.begin(), vecRecord.end());
}

// A region that places the rock twice, the rock with its geometry (which no
// parser understands) and mapping, the material of the mapping with one slot,
// and an object whose geometry is missing.
formats::CContainer MakeContainer()
{
    std::vector<std::uint32_t> vecRegion = {2};
    AddPlacement(vecRegion, OBJECT_ID);
    AddPlacement(vecRegion, OBJECT_ID);
    vecRegion.push_back(0);

    // Slot count, three texture keys, three colour channels, then the rest of
    // the size, which is a multiple of 24 bytes.
    std::vector<std::uint32_t> vecMaterial = {1, TEXTURE_KEY, NO_TEXTURE_KEY, NO_TEXTURE_KEY, 128, 64, 32};
    vecMaterial.resize(12, 0);

    const std::vector<formats::SContainerBlock> vecBlocks = {
        {1, REGION, REGION_ID, Words(vecRegion)},
        {ROCK_KEY, OBJECT, OBJECT_ID, Words({ROCK_KEY, GEOMETRY_ID, MAPPING_ID, 0, 0, 0, 0})},
        {ROCK_KEY, GEOMETRY, GEOMETRY_ID, Words({0})},
        {ROCK_KEY, MAPPING, MAPPING_ID, Words({MATERIAL_ID})},
        {ROCK_KEY, MATERIAL, MATERIAL_ID, Words(vecMaterial)},
        {2, OBJECT, LOST_OBJECT_ID, Words({2, MISSING_ID, 0, 0, 0, 0, 0})},
    };
    const std::vector<formats::SContainerName> vecNames = {
        {ROCK_KEY, 0, "Rock"}, {TEXTURE_KEY, 0, "rock.bmp"}, {NO_TEXTURE_KEY, 0, ""}};
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);
    return std::move(*container);
}

SEntryDetails Describe(const formats::CContainer& container, std::uint32_t uId)
{
    const formats::SContainerEntry* pEntry = container.FindById(uId);
    REQUIRE(pEntry != nullptr);
    return DescribeEntry(container, *pEntry, CReferenceIndex(container));
}

const SEntrySection* FindSection(const SEntryDetails& details, const std::string& strTitle)
{
    for (const SEntrySection& section : details.vecSections)
    {
        if (section.strTitle == strTitle)
        {
            return &section;
        }
    }
    return nullptr;
}

const SEntryField* FindField(const SEntryDetails& details, const std::string& strLabel)
{
    for (const SEntrySection& section : details.vecSections)
    {
        for (const SEntryField& field : section.vecFields)
        {
            if (field.strLabel == strLabel)
            {
                return &field;
            }
        }
    }
    return nullptr;
}

const SEntryTable* FindTable(const SEntryDetails& details, const std::string& strTitle)
{
    for (const SEntryTable& table : details.vecTables)
    {
        if (table.strTitle == strTitle)
        {
            return &table;
        }
    }
    return nullptr;
}

constexpr std::uint32_t TRIANGLES_ID = 0x80000001;
constexpr std::uint32_t UV_MAPPING_ID = 0x80000002;

// A triangle model (see triangle_block.hpp) and a mapping with two texture
// coordinates for its triangle, slot 3.
formats::CContainer MakeModelContainer()
{
    std::vector<std::uint8_t> vecMapping;
    for (const std::uint32_t uWord : {0U, 2U, 1U})
    {
        amber::tests::AppendU32(vecMapping, uWord);
    }
    amber::tests::AppendFloats(vecMapping, {0.5F, 0.25F, 1.0F, 0.0F});
    for (const std::uint32_t uWord : {0U, 1U, 0U, 3U})
    {
        amber::tests::AppendU32(vecMapping, uWord);
    }
    const std::vector<formats::SContainerBlock> vecBlocks = {
        {ROCK_KEY, GEOMETRY, TRIANGLES_ID, amber::tests::MakeTriangleBlock()},
        {ROCK_KEY, MAPPING, UV_MAPPING_ID, vecMapping},
    };
    const std::vector<formats::SContainerName> vecNames = {{ROCK_KEY, 0, "Rock"}};
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);
    return std::move(*container);
}

} // namespace

TEST_CASE("every entry starts with its directory fields")
{
    const formats::CContainer container = MakeContainer();
    const SEntryDetails details = Describe(container, OBJECT_ID);
    REQUIRE(!details.vecSections.empty());
    CHECK(details.vecSections[0].strTitle == "Entry");
    CHECK(FindField(details, "ID")->strValue == "80000002");
    CHECK(FindField(details, "Type")->strValue == "object");
    CHECK(FindField(details, "Name")->strValue == "Rock");
    CHECK(FindField(details, "Size")->strValue == "28");
    CHECK(details.strError.empty());
}

TEST_CASE("an object refers to its geometry and mapping")
{
    const formats::CContainer container = MakeContainer();
    const SEntryDetails details = Describe(container, OBJECT_ID);
    const SEntryField* pGeometry = FindField(details, "Geometry");
    REQUIRE(pGeometry != nullptr);
    CHECK(pGeometry->target == GEOMETRY_ID);
    CHECK(pGeometry->strValue == "80000003 geometry Rock");
    const SEntryField* pMapping = FindField(details, "Mapping");
    REQUIRE(pMapping != nullptr);
    CHECK(pMapping->target == MAPPING_ID);
}

TEST_CASE("a reference to a block that is not in the file has no target")
{
    const formats::CContainer container = MakeContainer();
    const SEntryDetails details = Describe(container, LOST_OBJECT_ID);
    const SEntryField* pGeometry = FindField(details, "Geometry");
    REQUIRE(pGeometry != nullptr);
    CHECK_FALSE(pGeometry->target.has_value());
    CHECK(pGeometry->strValue == "80000099 (not in the file)");
    const SEntryField* pMapping = FindField(details, "Mapping");
    REQUIRE(pMapping != nullptr);
    CHECK_FALSE(pMapping->target.has_value());
    CHECK(pMapping->strValue == "none");
}

TEST_CASE("a material lists its slots with texture names and colour")
{
    const formats::CContainer container = MakeContainer();
    const SEntryDetails details = Describe(container, MATERIAL_ID);
    CHECK(FindField(details, "Slots")->strValue == "1");
    CHECK(FindField(details, "Slot 0 texture")->strValue == "rock.bmp");
    CHECK(FindField(details, "Slot 0 opacity")->strValue == "none");
    CHECK(FindField(details, "Slot 0 bump map")->strValue == "none");
    const SEntryField* pColour = FindField(details, "Slot 0 colour");
    REQUIRE(pColour != nullptr);
    CHECK(pColour->strValue == "128 64 32");
    REQUIRE(pColour->colour.has_value());
    CHECK(*pColour->colour == std::array<std::uint8_t, 3>{128, 64, 32});
    CHECK_FALSE(FindField(details, "Slot 0 texture")->colour.has_value());
}

TEST_CASE("the texture of a material slot is found in the texture files")
{
    constexpr std::uint32_t START = 0x1234;
    const formats::CContainer container = MakeContainer();
    const formats::SContainerEntry* pMaterial = container.FindById(MATERIAL_ID);
    REQUIRE(pMaterial != nullptr);
    const CReferenceIndex references(container);
    const std::vector<amber::toolkit::STextureSlot> vecSlots = {{"rock.bmp", ""}};

    const std::uint32_t uRock = formats::ComputeTextureId("rock.bmp", "", 1.0F, START);
    const CTextureFinder finder({uRock}, START, vecSlots, {});
    const SEntryDetails found = DescribeEntry(container, *pMaterial, references, &finder);
    const SEntryField* pTexture = FindField(found, "Slot 0 texture");
    REQUIRE(pTexture != nullptr);
    CHECK(pTexture->texture == uRock);
    CHECK(pTexture->strValue == "rock.bmp");
    CHECK_FALSE(FindField(found, "Slot 0 bump map")->texture.has_value());

    const CTextureFinder other({0xDEADBEEF}, START, vecSlots, {});
    const SEntryDetails missing = DescribeEntry(container, *pMaterial, references, &other);
    CHECK_FALSE(FindField(missing, "Slot 0 texture")->texture.has_value());
    CHECK(FindField(missing, "Slot 0 texture")->strValue == "rock.bmp (not in the texture files)");

    // Without texture files the name is plain text.
    CHECK(FindField(Describe(container, MATERIAL_ID), "Slot 0 texture")->strValue == "rock.bmp");
}

TEST_CASE("a texture lists its fields and the material slots that show it")
{
    constexpr std::uint32_t START = 0x1234;
    const formats::CContainer container = MakeContainer();
    const std::uint32_t uRock = formats::ComputeTextureId("rock.bmp", "", 1.0F, START);
    const std::vector<amber::toolkit::STextureSlot> vecSlots = {{"rock.bmp", ""}};
    const CTextureFinder finder({uRock}, START, vecSlots, {});

    // The base image and one mipmap of the rock.
    amber::toolkit::SLevelTextures textures;
    textures.files.directory.vecRecords = {{0, 64, 32, 128, 16, 0, 2, uRock, 0}, {0, 32, 16, 64, 16, 0, 2, uRock, 1}};
    textures.list.vecTextures = {{textures.files.directory.vecRecords.data(), "rock.bmp", "rock"}};

    const amber::toolkit::CTextureUseIndex uses(container, finder);
    REQUIRE(uses.GetUses(uRock).size() == 1);
    CHECK(uses.GetUses(uRock)[0].uMaterialId == MATERIAL_ID);
    CHECK(uses.GetUses(uRock)[0].uSlot == 0);
    CHECK(uses.GetUses(0xDEADBEEF).empty());

    formats::SImage image;
    image.bTransparent = true;
    image.bBlended = true;
    const SEntryDetails details = amber::toolkit::DescribeTexture(container, textures, 0, &uses, &image);
    REQUIRE(!details.vecSections.empty());
    CHECK(details.vecSections[0].strTitle == "Texture");
    CHECK(FindField(details, "Name")->strValue == "rock.bmp");
    CHECK(FindField(details, "Export name")->strValue == "rock");
    CHECK(FindField(details, "Size")->strValue == "64 x 32");
    CHECK(FindField(details, "Palette")->strValue == "2");
    CHECK(FindField(details, "Mipmaps")->strValue == "1");
    CHECK(FindField(details, "Relief")->strValue == "no");
    CHECK(FindField(details, "Transparency")->strValue == "blended");
    const SEntrySection* pUsedBy = FindSection(details, "Used by");
    REQUIRE(pUsedBy != nullptr);
    REQUIRE(pUsedBy->vecFields.size() == 1);
    CHECK(pUsedBy->vecFields[0].target == MATERIAL_ID);
    CHECK(pUsedBy->vecFields[0].strValue == "80000005 material Rock, slot 0");

    // Without the decoded image and the uses only the fields of the directory.
    const SEntryDetails plain = amber::toolkit::DescribeTexture(container, textures, 0, nullptr, nullptr);
    CHECK(FindField(plain, "Relief") == nullptr);
    CHECK(FindSection(plain, "Used by") == nullptr);
    CHECK(amber::toolkit::DescribeTexture(container, textures, 1, &uses, nullptr).vecSections.empty());
}

TEST_CASE("a block that cannot be read keeps its directory fields and the reason")
{
    const formats::CContainer container = MakeContainer();
    const SEntryDetails details = Describe(container, GEOMETRY_ID);
    CHECK(FindSection(details, "Entry") != nullptr);
    CHECK(FindSection(details, "Content") == nullptr);
    CHECK_FALSE(details.strError.empty());
}

TEST_CASE("a region lists its placements with a link to the object")
{
    const formats::CContainer container = MakeContainer();
    const SEntryDetails details = Describe(container, REGION_ID);
    const SEntryTable* pPlacements = FindTable(details, "Placements");
    REQUIRE(pPlacements != nullptr);
    REQUIRE(pPlacements->GetRowCount() == 2);
    CHECK(pPlacements->vecColumns.size() == 11);
    CHECK(pPlacements->GetCell(1, 0) == "1");
    CHECK(pPlacements->GetCell(1, 1) == "Rock");
    CHECK(pPlacements->GetCell(1, 2) == "80000002 Rock");
    CHECK(pPlacements->GetCell(1, 3) == "0");
    CHECK(pPlacements->GetCell(1, 9) == "1");
    CHECK(pPlacements->GetCell(1, 10) == "none");
    CHECK(pPlacements->linkColumn == 2);
    REQUIRE(pPlacements->vecTargets.size() == 2);
    CHECK(pPlacements->vecTargets[1] == OBJECT_ID);
    CHECK(details.vecTables.size() == 1);

    // The field that counts the placements opens the table.
    CHECK(FindField(details, "Placements")->table == 0);
    CHECK_FALSE(FindField(details, "Value table")->table.has_value());
}

TEST_CASE("a triangle model lists its points, triangles and normals")
{
    const formats::CContainer container = MakeModelContainer();
    const SEntryDetails details = Describe(container, TRIANGLES_ID);

    const SEntryTable* pPoints = FindTable(details, "Points");
    REQUIRE(pPoints != nullptr);
    REQUIRE(pPoints->GetRowCount() == 3);
    CHECK(pPoints->GetCell(1, 1) == "1");
    CHECK(pPoints->GetCell(2, 2) == "1");

    const SEntryTable* pTriangles = FindTable(details, "Triangles");
    REQUIRE(pTriangles != nullptr);
    REQUIRE(pTriangles->GetRowCount() == 1);
    CHECK(pTriangles->GetCell(0, 3) == "2");
    CHECK(pTriangles->GetCell(0, 6) == "1");
    CHECK_FALSE(pTriangles->linkColumn.has_value());

    const SEntryTable* pCorners = FindTable(details, "Corner normals");
    REQUIRE(pCorners != nullptr);
    REQUIRE(pCorners->GetRowCount() == 3);
    CHECK(pCorners->GetCell(2, 1) == "0");
    CHECK(pCorners->GetCell(2, 2) == "2");
    CHECK(pCorners->GetCell(2, 4) == "1");

    const SEntryTable* pExtra = FindTable(details, "Extra points");
    REQUIRE(pExtra != nullptr);
    CHECK(pExtra->GetCell(0, 3) == "9");

    // Each count opens its table; the face normals are part of the triangles.
    for (const char* szList : {"Points", "Triangles", "Corner normals", "Extra points"})
    {
        const SEntryField* pField = FindField(details, szList);
        REQUIRE(pField != nullptr);
        REQUIRE(pField->table.has_value());
        CHECK(details.vecTables[*pField->table].strTitle == szList);
    }
    CHECK_FALSE(FindField(details, "Face normals")->table.has_value());
}

TEST_CASE("a mapping lists its texture coordinates and triangles")
{
    const formats::CContainer container = MakeModelContainer();
    const SEntryDetails details = Describe(container, UV_MAPPING_ID);

    const SEntryTable* pCoordinates = FindTable(details, "Texture coordinates");
    REQUIRE(pCoordinates != nullptr);
    REQUIRE(pCoordinates->GetRowCount() == 2);
    CHECK(pCoordinates->GetCell(0, 1) == "0.5");
    CHECK(pCoordinates->GetCell(0, 2) == "0.25");

    const SEntryTable* pTriangles = FindTable(details, "Triangles");
    REQUIRE(pTriangles != nullptr);
    REQUIRE(pTriangles->GetRowCount() == 1);
    CHECK(pTriangles->GetCell(0, 2) == "1");
    CHECK(pTriangles->GetCell(0, 4) == "3");

    CHECK(amber::toolkit::TableToText(*pCoordinates) == "#\tU\tV\n0\t0.5\t0.25\n1\t1\t0\n");
}

TEST_CASE("empty lists and blocks without lists have no tables")
{
    const formats::CContainer container = MakeContainer();
    // The short mapping names only its material.
    CHECK(Describe(container, MAPPING_ID).vecTables.empty());
    CHECK(Describe(container, MATERIAL_ID).vecTables.empty());
    CHECK(Describe(container, OBJECT_ID).vecTables.empty());
}

TEST_CASE("the blocks that refer to an entry are listed once each")
{
    const formats::CContainer container = MakeContainer();
    const CReferenceIndex references(container);
    CHECK(references.GetReferrers(OBJECT_ID).size() == 1);
    CHECK(references.GetReferrers(OBJECT_ID)[0] == REGION_ID);
    REQUIRE(references.GetReferrers(GEOMETRY_ID).size() == 1);
    CHECK(references.GetReferrers(GEOMETRY_ID)[0] == OBJECT_ID);
    REQUIRE(references.GetReferrers(MATERIAL_ID).size() == 1);
    CHECK(references.GetReferrers(MATERIAL_ID)[0] == MAPPING_ID);
    CHECK(references.GetReferrers(REGION_ID).empty());
    CHECK(references.GetReferrers(MISSING_ID).size() == 1);

    const SEntryDetails details = Describe(container, MATERIAL_ID);
    const SEntrySection* pUsedBy = FindSection(details, "Used by");
    REQUIRE(pUsedBy != nullptr);
    REQUIRE(pUsedBy->vecFields.size() == 1);
    CHECK(pUsedBy->vecFields[0].strLabel == "mapping");
    CHECK(pUsedBy->vecFields[0].target == MAPPING_ID);
}
