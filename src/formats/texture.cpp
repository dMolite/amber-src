/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture.cpp
 * Purpose: Unpacking, decoding and naming of textures.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/texture.hpp"

#include "formats/binary_read.hpp"
#include "formats/crc32.hpp"
#include "formats/lzss.hpp"

#include <algorithm>
#include <array>
#include <bit>

namespace amber::formats
{

namespace
{

// The game starts writing the window here. What the window holds before is not
// known; only a few matches read it.
constexpr SLzssWindow WINDOW = {4078, 0};
// Far above the largest texture of the original files.
constexpr std::uint32_t MAX_EDGE = 4096;
constexpr std::size_t MAX_PALETTE_SIZE = 65536;
constexpr std::uint32_t TRANSPARENT_COLOUR = 0x0000FF;

struct SStartValue
{
    std::string_view strLevel;
    std::uint32_t uValue;
};

// Recovered from the data of the levels, their source is not known.
constexpr std::array<SStartValue, 10> START_VALUES = {{
    {"as", 0x4724837F},
    {"be", 0x4724837F},
    {"ij", 0x4724837F},
    {"it", 0x4724837F},
    {"jr", 0x4724837F},
    {"as2", 0x395A8369},
    {"lab", 0x395A8369},
    {"sum", 0x395A8369},
    {"testscene", 0x3B35A2F8},
    {"testscnnght", 0xEF107591},
}};

char ToLowerAscii(char cCharacter)
{
    return cCharacter >= 'A' && cCharacter <= 'Z' ? static_cast<char>(cCharacter - 'A' + 'a') : cCharacter;
}

std::string ToLower(std::string_view strText)
{
    std::string strResult(strText);
    std::transform(strResult.begin(), strResult.end(), strResult.begin(), ToLowerAscii);
    return strResult;
}

std::uint32_t Crc32Text(std::string_view strText, std::uint32_t uStart)
{
    const std::vector<std::uint8_t> vecBytes(strText.begin(), strText.end());
    return Crc32(vecBytes, uStart);
}

} // namespace

std::optional<std::vector<std::uint8_t>> UnpackTextureData(std::span<const std::uint8_t> data, std::string& strError)
{
    if (data.size() < 4)
    {
        strError = "texture data is too small";
        return std::nullopt;
    }
    const std::size_t uExpected = ReadU32(data, 0);
    if (uExpected > MAX_UNPACKED_SIZE)
    {
        strError = "texture data announces an implausibly large size";
        return std::nullopt;
    }
    auto output = UnpackLzss(data.subspan(4), uExpected, WINDOW);
    if (!output)
    {
        strError = "texture data ends too early";
    }
    return output;
}

std::optional<SImage> DecodeTexture(const STextureDirectory& directory, const STextureRecord& record,
                                    std::span<const std::uint8_t> pixels, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (record.uWidth == 0 || record.uHeight == 0 || record.uWidth > MAX_EDGE || record.uHeight > MAX_EDGE)
    {
        return Fail("texture has an implausible size");
    }
    if (record.uBitsPerTexel != 8 && record.uBitsPerTexel != 16)
    {
        return Fail("texture has an unknown number of bits per texel");
    }
    if (record.uPalette >= directory.vecPalettes.size())
    {
        return Fail("texture has no palette");
    }
    const std::vector<std::uint32_t>& vecColours = directory.vecPalettes[record.uPalette].vecColours;
    if (vecColours.empty() || vecColours.size() > MAX_PALETTE_SIZE)
    {
        return Fail("texture has an unusable palette");
    }

    const std::uint64_t uTexelSize = record.uBitsPerTexel / 8;
    const std::uint64_t uRowSize = record.uWidth * uTexelSize;
    const std::uint64_t uEnd = record.uPixelOffset + std::uint64_t{record.uHeight - 1} * record.uRowPitch + uRowSize;
    if (uEnd > pixels.size())
    {
        return Fail("texture lies outside the pixel data");
    }

    // In 16 bit textures the highest bits are the palette index, as many as the
    // palette size needs.
    const auto uIndexBits = static_cast<unsigned>(std::max(1, std::bit_width(vecColours.size() - 1)));
    const unsigned uShift = 16U - uIndexBits;
    const bool bHasTransparentColour = vecColours[0] == TRANSPARENT_COLOUR;

    SImage image;
    image.uWidth = record.uWidth;
    image.uHeight = record.uHeight;
    image.vecRgba.reserve(std::size_t{record.uWidth} * record.uHeight * 4);
    for (std::uint32_t y = 0; y < record.uHeight; ++y)
    {
        std::size_t uPos = record.uPixelOffset + std::size_t{y} * record.uRowPitch;
        for (std::uint32_t x = 0; x < record.uWidth; ++x, uPos += uTexelSize)
        {
            const std::size_t uIndex = uTexelSize == 1
                                           ? pixels[uPos]
                                           : (pixels[uPos] | static_cast<unsigned>(pixels[uPos + 1]) << 8U) >> uShift;
            if (uIndex >= vecColours.size())
            {
                return Fail("texture refers to a missing palette colour");
            }
            const bool bTransparent = bHasTransparentColour && uIndex == 0;
            // Black below transparent texels, so that filtering adds no blue.
            const std::uint32_t uColour = bTransparent ? 0 : vecColours[uIndex];
            image.vecRgba.insert(image.vecRgba.end(),
                                 {static_cast<std::uint8_t>(uColour >> 16U), static_cast<std::uint8_t>(uColour >> 8U),
                                  static_cast<std::uint8_t>(uColour),
                                  static_cast<std::uint8_t>(bTransparent ? 0 : 255)});
            image.bTransparent = image.bTransparent || bTransparent;
        }
    }
    return image;
}

std::optional<std::uint32_t> FindTextureStartValue(std::string_view strLevel)
{
    const std::string strWanted = ToLower(strLevel);
    for (const SStartValue& entry : START_VALUES)
    {
        if (entry.strLevel == strWanted)
        {
            return entry.uValue;
        }
    }
    return std::nullopt;
}

std::uint32_t ComputeTextureId(std::string_view strFirstName, std::string_view strThirdName, float flSuffix,
                               std::uint32_t uStartValue)
{
    const auto uBits = std::bit_cast<std::uint32_t>(flSuffix);
    const std::array<std::uint8_t, 4> suffix = {
        static_cast<std::uint8_t>(uBits), static_cast<std::uint8_t>(uBits >> 8U),
        static_cast<std::uint8_t>(uBits >> 16U), static_cast<std::uint8_t>(uBits >> 24U)};

    const std::string strFirst = ToLower(strFirstName);
    if (strThirdName.empty())
    {
        return Crc32(suffix, Crc32Text(strFirst, uStartValue));
    }
    const std::uint32_t uStart = Crc32Text(strFirst, uStartValue) ^ uStartValue;
    return Crc32(suffix, Crc32Text(ToLower(strThirdName), uStart));
}

} // namespace amber::formats
