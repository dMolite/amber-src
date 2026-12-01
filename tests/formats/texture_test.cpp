/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_test.cpp
 * Purpose: Tests of the checksum, the texture directory and the decoding of
 *          textures with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/crc32.hpp"
#include "formats/texture.hpp"
#include "formats/texture_directory.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t PALETTE = 32;
constexpr std::size_t RECORD = PALETTE + 16 + 3 * 4;

// One palette with three colours and one record.
std::vector<std::uint8_t> MakeDirectory()
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : {0x130U, 16U, std::uint32_t{RECORD}, 1U, 32U, 1U, 0x600000U, 8U})
    {
        AppendU32(vecData, uValue);
    }
    // size, number of colours, ID, colours, one unknown value
    for (const std::uint32_t uValue : {28U, 3U, 0xABU, 0x0000FFU, 0x112233U, 0x445566U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    for (const std::uint32_t uValue : {56U, 0U, 2U, 2U, 2U, 8U, 0x808080U, 0U, 0U, 0U, 0U, 0U, 77U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    return vecData;
}

std::string ErrorOf(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    return amber::formats::ParseTextureDirectory(vecData, strError) ? "" : strError;
}

std::string ErrorWith(std::size_t uOffset, std::uint32_t uValue)
{
    auto vecData = MakeDirectory();
    SetU32(vecData, uOffset, uValue);
    return ErrorOf(vecData);
}

amber::formats::STextureDirectory Parsed()
{
    std::string strError;
    return *amber::formats::ParseTextureDirectory(MakeDirectory(), strError);
}

std::uint32_t Checksum(std::string_view strText, std::uint32_t uStart = 0)
{
    const std::vector<std::uint8_t> vecData(strText.begin(), strText.end());
    return amber::formats::Crc32(vecData, uStart);
}

} // namespace

TEST_CASE("CRC32 matches the published check value and can be continued")
{
    CHECK(Checksum("123456789") == 0xCBF43926);
    CHECK(Checksum("") == 0);
    CHECK(Checksum("6789", Checksum("12345")) == Checksum("123456789"));
}

TEST_CASE("texture directory delivers palettes and records")
{
    const amber::formats::STextureDirectory directory = Parsed();
    REQUIRE(directory.vecPalettes.size() == 1);
    CHECK(directory.vecPalettes[0].uId == 0xAB);
    REQUIRE(directory.vecPalettes[0].vecColours.size() == 3);
    CHECK(directory.vecPalettes[0].vecColours[2] == 0x445566);
    REQUIRE(directory.vecRecords.size() == 1);
    CHECK(directory.vecRecords[0].uWidth == 2);
    CHECK(directory.vecRecords[0].uBitsPerTexel == 8);
    CHECK(directory.vecRecords[0].uTextureId == 77);
}

TEST_CASE("texture directory rejects damaged data")
{
    CHECK(ErrorOf({}) == "texture directory is too small");
    CHECK(ErrorWith(0, 1) == "texture directory has an unknown version");
    CHECK(ErrorWith(8, 0xFFFFFFFF) == "texture records do not match the file size");
    CHECK(ErrorWith(12, 0xFFFFFFFF) == "texture records do not match the file size");
    CHECK(ErrorWith(16, 0xFFFFFFFF) == "palettes lie outside their area");
    CHECK(ErrorWith(20, 2) == "palettes lie outside their area");
    CHECK(ErrorWith(PALETTE, 0xFFFFFFFF) == "palette size does not match its colours");
    CHECK(ErrorWith(PALETTE + 4, 0xFFFFFFFF) == "palette size does not match its colours");
    CHECK(ErrorWith(RECORD, 52) == "texture record has an unknown size");
}

TEST_CASE("8 bit texels are palette numbers, pure blue is transparent")
{
    const amber::formats::STextureDirectory directory = Parsed();
    const std::vector<std::uint8_t> vecPixels = {0, 1, 2, 1};
    std::string strError;
    const auto image = amber::formats::DecodeTexture(directory, directory.vecRecords[0], vecPixels, strError);
    REQUIRE_MESSAGE(image.has_value(), strError);
    CHECK(image->bTransparent);
    const std::vector<std::uint8_t> vecExpected = {0,    0,    0,    0,   0x11, 0x22, 0x33, 255,
                                                   0x44, 0x55, 0x66, 255, 0x11, 0x22, 0x33, 255};
    CHECK(image->vecRgba == vecExpected);
    CHECK(image->vecNormals.empty());
}

TEST_CASE("16 bit texels keep the palette number in their highest bits")
{
    const amber::formats::STextureDirectory directory = Parsed();
    amber::formats::STextureRecord record = directory.vecRecords[0];
    record.uWidth = 1;
    record.uHeight = 1;
    record.uBitsPerTexel = 16;
    // Three colours need two bits; the lower bits are ignored.
    const std::vector<std::uint8_t> vecPixels = {0xFF, 0xBF};
    std::string strError;
    const auto image = amber::formats::DecodeTexture(directory, record, vecPixels, strError);
    REQUIRE_MESSAGE(image.has_value(), strError);
    CHECK(image->vecRgba == std::vector<std::uint8_t>{0x44, 0x55, 0x66, 255});
}

TEST_CASE("16 bit textures deliver the normals of their relief")
{
    const amber::formats::STextureDirectory directory = Parsed();
    amber::formats::STextureRecord record = directory.vecRecords[0];
    record.uWidth = 4;
    record.uHeight = 1;
    record.uRowPitch = 8;
    record.uBitsPerTexel = 16;
    // Colour 1 in the highest two bits. Flat (inclination 15, direction 48),
    // then leaning fully (inclination 0) in the directions 0, 16 and 32.
    const std::vector<std::uint8_t> vecPixels = {0x0F, 0x43, 0x00, 0x40, 0x00, 0x41, 0x00, 0x42};
    std::string strError;
    const auto image = amber::formats::DecodeTexture(directory, record, vecPixels, strError);
    REQUIRE_MESSAGE(image.has_value(), strError);
    const std::vector<std::uint8_t> vecExpected = {128, 128, 255, 255, 128, 255, 128, 255,
                                                   1,   128, 128, 255, 128, 1,   128, 255};
    CHECK(image->vecNormals == vecExpected);
}

TEST_CASE("16 bit texels without palette hold colour and opacity")
{
    const amber::formats::STextureDirectory directory = Parsed();
    amber::formats::STextureRecord record = directory.vecRecords[0];
    record.uWidth = 2;
    record.uHeight = 2;
    record.uRowPitch = 6;
    record.uBitsPerTexel = 16;
    record.uPalette = 0xFFFFFFFF;
    // Two rows with two bytes between them: 0x8123 and 0xF000, then 0x0FFF and
    // 0xFFFF.
    const std::vector<std::uint8_t> vecPixels = {0x23, 0x81, 0x00, 0xF0, 0xEE, 0xEE, 0xFF, 0x0F, 0xFF, 0xFF};
    std::string strError;
    const auto image = amber::formats::DecodeTexture(directory, record, vecPixels, strError);
    REQUIRE_MESSAGE(image.has_value(), strError);
    const std::vector<std::uint8_t> vecExpected = {17, 34, 51, 136, 0, 0, 0, 255, 255, 255, 255, 0, 255, 255, 255, 255};
    CHECK(image->vecRgba == vecExpected);
    CHECK(image->bBlended);
    CHECK(image->bTransparent);
    CHECK(image->vecNormals.empty());

    record.uRowPitch = 7;
    CHECK_FALSE(amber::formats::DecodeTexture(directory, record, vecPixels, strError).has_value());
    CHECK(strError == "texture lies outside the pixel data");
}

TEST_CASE("textures with a palette are not blended")
{
    const amber::formats::STextureDirectory directory = Parsed();
    std::string strError;
    const auto image = amber::formats::DecodeTexture(directory, directory.vecRecords[0],
                                                     std::vector<std::uint8_t>{0, 1, 2, 1}, strError);
    REQUIRE_MESSAGE(image.has_value(), strError);
    CHECK_FALSE(image->bBlended);
}

TEST_CASE("decoding rejects records that do not fit")
{
    const amber::formats::STextureDirectory directory = Parsed();
    const std::vector<std::uint8_t> vecPixels = {0, 1, 2, 3};
    const auto Reason = [&](amber::formats::STextureRecord record)
    {
        std::string strError;
        return amber::formats::DecodeTexture(directory, record, vecPixels, strError) ? std::string() : strError;
    };
    const amber::formats::STextureRecord good = directory.vecRecords[0];
    CHECK(Reason(good) == "texture refers to a missing palette colour");

    amber::formats::STextureRecord record = good;
    record.uWidth = 0;
    CHECK(Reason(record) == "texture has an implausible size");
    record = good;
    record.uBitsPerTexel = 12;
    CHECK(Reason(record) == "texture has an unknown number of bits per texel");
    record = good;
    record.uPalette = 0xFFFFFFFF;
    CHECK(Reason(record) == "texture has no palette");
    record = good;
    record.uPixelOffset = 0xFFFFFFFF;
    CHECK(Reason(record) == "texture lies outside the pixel data");
    record = good;
    record.uRowPitch = 0xFFFFFFFF;
    CHECK(Reason(record) == "texture lies outside the pixel data");
}

TEST_CASE("texture data starts its window at position 4078")
{
    // Three literals, then a match that reads them back from their position.
    std::vector<std::uint8_t> vecData;
    AppendU32(vecData, 6);
    vecData.insert(vecData.end(), {0x07, 'a', 'b', 'c', 0xEE, 0xF0});
    std::string strError;
    const auto result = amber::formats::UnpackTextureData(vecData, strError);
    REQUIRE_MESSAGE(result.has_value(), strError);
    CHECK(std::string(result->begin(), result->end()) == "abcabc");

    CHECK_FALSE(amber::formats::UnpackTextureData(std::vector<std::uint8_t>{1, 0}, strError).has_value());
    CHECK(strError == "texture data is too small");
    SetU32(vecData, 0, 100);
    CHECK_FALSE(amber::formats::UnpackTextureData(vecData, strError).has_value());
    CHECK(strError == "texture data ends too early");
}

TEST_CASE("CRC32 can be run backwards")
{
    const std::vector<std::uint8_t> vecData = {'n', 'a', 'm', 'e', 0x00, 0xFF, 0x80, 0x3F};
    for (const std::uint32_t uStart : {0U, 1U, 0x4724837FU, 0xFFFFFFFFU})
    {
        CHECK(amber::formats::ReverseCrc32(vecData, amber::formats::Crc32(vecData, uStart)) == uStart);
    }
    CHECK(amber::formats::ReverseCrc32({}, 1234) == 1234);
}

TEST_CASE("the start value is found from texture names and IDs")
{
    const std::uint32_t uStart = 0xC0FFEE11;
    std::vector<std::string> vecNames;
    // IDs that belong to no name must not disturb.
    std::vector<std::uint32_t> vecIds = {1, 2, 3, 0xFFFFFFFF};
    for (int i = 0; i < 200; ++i)
    {
        vecNames.push_back("Map\\Texture" + std::to_string(i) + ".bmp");
        // Some textures use another suffix.
        vecIds.push_back(amber::formats::ComputeTextureId(vecNames.back(), "", i % 5 == 0 ? 1.2F : 1.0F, uStart));
    }
    CHECK(amber::formats::RecoverTextureStartValue(vecNames, vecIds) == uStart);
}

TEST_CASE("the start value needs several matching names")
{
    const std::uint32_t uStart = 99;
    const std::uint32_t uId = amber::formats::ComputeTextureId("a", "", 1.0F, uStart);
    CHECK_FALSE(amber::formats::RecoverTextureStartValue({}, std::vector<std::uint32_t>{uId}));
    CHECK_FALSE(amber::formats::RecoverTextureStartValue({"a"}, {}));
    // A repeated name is no second witness.
    CHECK_FALSE(amber::formats::RecoverTextureStartValue({"a", "A"}, std::vector<std::uint32_t>{uId}));

    // Names of different lengths, so that no wrong pairs agree.
    const std::vector<std::string> vecNames = {"a", "bb", "ccc"};
    std::vector<std::uint32_t> vecIds;
    for (const std::string& strName : vecNames)
    {
        vecIds.push_back(amber::formats::ComputeTextureId(strName, "", 1.0F, uStart));
    }
    CHECK(amber::formats::RecoverTextureStartValue(vecNames, vecIds) == uStart);
    vecIds.pop_back();
    CHECK_FALSE(amber::formats::RecoverTextureStartValue(vecNames, vecIds));
}

TEST_CASE("texture IDs ignore case and depend on suffix and bump map")
{
    const std::uint32_t uStart = 0x1234;
    const std::uint32_t uPlain = amber::formats::ComputeTextureId("Map\\Leaf.bmp", "", 1.0F, uStart);
    CHECK(uPlain == amber::formats::ComputeTextureId("map\\leaf.BMP", "", 1.0F, uStart));
    CHECK(uPlain != amber::formats::ComputeTextureId("Map\\Leaf.bmp", "", 1.2F, uStart));
    CHECK(uPlain == Checksum(std::string_view("map\\leaf.bmp\x00\x00\x80\x3F", 16), uStart));

    const std::uint32_t uBump = amber::formats::ComputeTextureId("a", "B", 1.0F, uStart);
    CHECK(uBump == Checksum(std::string_view("b\x00\x00\x80\x3F", 5), Checksum("a", uStart) ^ uStart));
}
