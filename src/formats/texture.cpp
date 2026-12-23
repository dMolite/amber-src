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
#include "formats/text.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <functional>
#include <numbers>
#include <set>
#include <unordered_map>
#include <utility>

namespace amber::formats
{

namespace
{

// The data expects writing to start at this position, in a window filled with 0.
constexpr SLzssWindow WINDOW = {4078, 0};
// Far above the largest texture of the original files.
constexpr std::uint32_t MAX_EDGE = 4096;
constexpr std::size_t MAX_PALETTE_SIZE = 65536;
constexpr std::uint32_t TRANSPARENT_COLOR = 0x0000FF;

// Enough names to make the start value of a level stand out clearly.
constexpr std::size_t MAX_RECOVERY_NAMES = 64;
// Wrong pairs can agree with each other: two names of the same length give the
// same value when their IDs are swapped. So the best candidates are compared
// with all names, and fewer matches than this prove nothing.
constexpr std::size_t MAX_CANDIDATES = 16;
constexpr std::size_t MIN_MATCHES = 3;

// Bits 0 to 3 of a 16 bit texel are the inclination, 15 is flat. Bits 4 to 9
// are the direction in which the normal leans.
constexpr unsigned INCLINATION_MASK = 0x0F;
constexpr unsigned DIRECTION_SHIFT = 4;
constexpr unsigned DIRECTION_COUNT = 64;
// Height of the normal above the surface per step of the inclination: 6 degrees,
// so 15 steps are upright.
constexpr float RADIANS_PER_INCLINATION = std::numbers::pi_v<float> / 30.0F;

// A component of a normal, -1 to 1, as a byte.
std::uint8_t ToNormalByte(float flValue)
{
    // 0 is stored exactly, so that flat texels stay flat.
    return static_cast<std::uint8_t>(128 + std::lround(flValue * 127.0F));
}

void AppendNormal(std::vector<std::uint8_t>& vecNormals, unsigned uTexel)
{
    const float flElevation = static_cast<float>(uTexel & INCLINATION_MASK) * RADIANS_PER_INCLINATION;
    const float flDirection = static_cast<float>((uTexel >> DIRECTION_SHIFT) % DIRECTION_COUNT) * 2.0F *
                              std::numbers::pi_v<float> / static_cast<float>(DIRECTION_COUNT);
    const float flLean = std::cos(flElevation);
    vecNormals.insert(vecNormals.end(),
                      {ToNormalByte(-flLean * std::sin(flDirection)), ToNormalByte(flLean * std::cos(flDirection)),
                       ToNormalByte(std::sin(flElevation)), 255});
}

bool FitsPixelData(const STextureRecord& record, std::span<const std::uint8_t> pixels)
{
    const std::uint64_t uRowSize = std::uint64_t{record.uWidth} * (record.uBitsPerTexel / 8);
    const std::uint64_t uEnd = record.uPixelOffset + std::uint64_t{record.uHeight - 1} * record.uRowPitch + uRowSize;
    return uEnd <= pixels.size();
}

// A 16 bit record without palette that fits the pixel data. Each texel holds
// opacity, red, green and blue with 4 bits each, from the highest bits down.
SImage DecodeDirectColor(const STextureRecord& record, std::span<const std::uint8_t> pixels)
{
    // Spreads 0 to 15 over 0 to 255.
    const auto Channel = [](unsigned uTexel, unsigned uShift)
    { return static_cast<std::uint8_t>(((uTexel >> uShift) & 0x0FU) * 17U); };

    SImage image;
    image.uWidth = record.uWidth;
    image.uHeight = record.uHeight;
    image.bBlended = true;
    image.vecRgba.reserve(std::size_t{record.uWidth} * record.uHeight * 4);
    for (std::uint32_t y = 0; y < record.uHeight; ++y)
    {
        std::size_t uPos = record.uPixelOffset + std::size_t{y} * record.uRowPitch;
        for (std::uint32_t x = 0; x < record.uWidth; ++x, uPos += 2)
        {
            const unsigned uTexel = pixels[uPos] | static_cast<unsigned>(pixels[uPos + 1]) << 8U;
            const std::uint8_t uOpacity = Channel(uTexel, 12);
            image.vecRgba.insert(image.vecRgba.end(),
                                 {Channel(uTexel, 8), Channel(uTexel, 4), Channel(uTexel, 0), uOpacity});
            image.bTransparent = image.bTransparent || uOpacity != 255;
        }
    }
    return image;
}

// The average color of the texels that are not transparent, as 0xRRGGBB;
// nothing if all are.
std::optional<std::uint32_t> AverageColor(const std::vector<std::uint8_t>& vecRgba)
{
    std::array<std::uint64_t, 3> sums{};
    std::uint64_t uCount = 0;
    for (std::size_t i = 0; i + 3 < vecRgba.size(); i += 4)
    {
        if (vecRgba[i + 3] == 0)
        {
            continue;
        }
        for (std::size_t uChannel = 0; uChannel < sums.size(); ++uChannel)
        {
            sums[uChannel] += vecRgba[i + uChannel];
        }
        ++uCount;
    }
    if (uCount == 0)
    {
        return std::nullopt;
    }
    std::uint32_t uColor = 0;
    for (const std::uint64_t uSum : sums)
    {
        uColor = uColor << 8U | static_cast<std::uint32_t>((uSum + uCount / 2) / uCount);
    }
    return uColor;
}

std::uint32_t Crc32Text(std::string_view strText, std::uint32_t uStart)
{
    const std::vector<std::uint8_t> vecBytes(strText.begin(), strText.end());
    return Crc32(vecBytes, uStart);
}

// The bytes of a float as they take part in a texture name.
std::array<std::uint8_t, 4> ToBytes(float flValue)
{
    const auto uBits = std::bit_cast<std::uint32_t>(flValue);
    return {static_cast<std::uint8_t>(uBits), static_cast<std::uint8_t>(uBits >> 8U),
            static_cast<std::uint8_t>(uBits >> 16U), static_cast<std::uint8_t>(uBits >> 24U)};
}

} // namespace

std::optional<std::vector<std::uint8_t>> UnpackTextureData(std::span<const std::uint8_t> data, std::string& strError,
                                                           CProgress* pProgress)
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
    auto output = UnpackLzss(data.subspan(4), uExpected, WINDOW, pProgress);
    if (!output)
    {
        strError = IsCanceled(pProgress) ? std::string(CANCELED) : "texture data ends too early";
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
    if (record.uPalette == NO_PALETTE && record.uBitsPerTexel == 16)
    {
        if (!FitsPixelData(record, pixels))
        {
            return Fail("texture lies outside the pixel data");
        }
        SImage image = DecodeDirectColor(record, pixels);
        image.uColor = record.uColor & 0xFFFFFFU;
        return image;
    }
    if (record.uPalette >= directory.vecPalettes.size())
    {
        return Fail("texture has no palette");
    }
    const std::vector<std::uint32_t>& vecColors = directory.vecPalettes[record.uPalette].vecColors;
    if (vecColors.empty() || vecColors.size() > MAX_PALETTE_SIZE)
    {
        return Fail("texture has an unusable palette");
    }

    const std::uint64_t uTexelSize = record.uBitsPerTexel / 8;
    if (!FitsPixelData(record, pixels))
    {
        return Fail("texture lies outside the pixel data");
    }

    // In 16 bit textures the highest bits are the palette index, as many as the
    // palette size needs.
    const auto uIndexBits = static_cast<unsigned>(std::max(1, std::bit_width(vecColors.size() - 1)));
    const unsigned uShift = 16U - uIndexBits;
    const bool bHasTransparentColor = vecColors[0] == TRANSPARENT_COLOR;

    SImage image;
    image.uWidth = record.uWidth;
    image.uHeight = record.uHeight;
    image.uColor = record.uColor & 0xFFFFFFU;
    image.vecRgba.reserve(std::size_t{record.uWidth} * record.uHeight * 4);
    const bool bHasRelief = uTexelSize == 2;
    if (bHasRelief)
    {
        image.vecNormals.reserve(image.vecRgba.capacity());
    }
    for (std::uint32_t y = 0; y < record.uHeight; ++y)
    {
        std::size_t uPos = record.uPixelOffset + std::size_t{y} * record.uRowPitch;
        for (std::uint32_t x = 0; x < record.uWidth; ++x, uPos += uTexelSize)
        {
            const unsigned uTexel =
                uTexelSize == 1 ? pixels[uPos] : pixels[uPos] | static_cast<unsigned>(pixels[uPos + 1]) << 8U;
            const std::size_t uIndex = uTexelSize == 1 ? uTexel : uTexel >> uShift;
            if (uIndex >= vecColors.size())
            {
                return Fail("texture refers to a missing palette color");
            }
            const bool bTransparent = bHasTransparentColor && uIndex == 0;
            // Black below transparent texels, so that filtering adds no blue.
            const std::uint32_t uColor = bTransparent ? 0 : vecColors[uIndex];
            image.vecRgba.insert(image.vecRgba.end(),
                                 {static_cast<std::uint8_t>(uColor >> 16U), static_cast<std::uint8_t>(uColor >> 8U),
                                  static_cast<std::uint8_t>(uColor),
                                  static_cast<std::uint8_t>(bTransparent ? 0 : 255)});
            image.bTransparent = image.bTransparent || bTransparent;
            if (bHasRelief)
            {
                AppendNormal(image.vecNormals, uTexel);
            }
        }
    }
    if (bHasRelief)
    {
        image.uColor = AverageColor(image.vecRgba).value_or(image.uColor);
    }
    return image;
}

std::optional<std::uint32_t> RecoverTextureStartValue(const std::vector<std::string>& vecNames,
                                                      std::span<const std::uint32_t> vecTextureIds)
{
    // Repetitions would count the same chance result several times.
    std::set<std::string> names;
    for (const std::string& strName : vecNames)
    {
        names.insert(ToLower(strName));
    }
    const std::set<std::uint32_t> ids(vecTextureIds.begin(), vecTextureIds.end());

    // The names are taken from all over the list, as neighbors often share the
    // suffix. Most textures use the suffix 1.0.
    const std::size_t uStep = std::max<std::size_t>(1, names.size() / MAX_RECOVERY_NAMES);
    const std::array<std::uint8_t, 4> suffix = ToBytes(1.0F);
    std::unordered_map<std::uint32_t, std::uint32_t> votes;
    std::size_t uPosition = 0;
    for (const std::string& strName : names)
    {
        if (uPosition++ % uStep != 0)
        {
            continue;
        }
        std::vector<std::uint8_t> vecInput(strName.begin(), strName.end());
        vecInput.insert(vecInput.end(), suffix.begin(), suffix.end());
        for (const std::uint32_t uId : ids)
        {
            ++votes[ReverseCrc32(vecInput, uId)];
        }
    }

    std::vector<std::pair<std::uint32_t, std::uint32_t>> vecCandidates;
    for (const auto& [uValue, uVotes] : votes)
    {
        if (uVotes > 1)
        {
            vecCandidates.emplace_back(uVotes, uValue);
        }
    }
    const std::size_t uKept = std::min(MAX_CANDIDATES, vecCandidates.size());
    std::partial_sort(vecCandidates.begin(), vecCandidates.begin() + static_cast<std::ptrdiff_t>(uKept),
                      vecCandidates.end(), std::greater<>());
    vecCandidates.resize(uKept);

    std::uint32_t uBest = 0;
    std::size_t uBestMatches = 0;
    bool bUnique = false;
    for (const auto& [uVotes, uValue] : vecCandidates)
    {
        const auto uMatches = static_cast<std::size_t>(
            std::count_if(names.begin(), names.end(), [&ids, uValue = uValue](const std::string& strName)
                          { return ids.contains(ComputeTextureId(strName, "", 1.0F, uValue)); }));
        if (uMatches > uBestMatches)
        {
            uBest = uValue;
            uBestMatches = uMatches;
            bUnique = true;
        }
        else if (uMatches == uBestMatches)
        {
            bUnique = false;
        }
    }
    if (!bUnique || uBestMatches < MIN_MATCHES)
    {
        return std::nullopt;
    }
    return uBest;
}

std::uint32_t ComputeTextureId(std::string_view strFirstName, std::string_view strThirdName, float flSuffix,
                               std::uint32_t uStartValue)
{
    const std::array<std::uint8_t, 4> suffix = ToBytes(flSuffix);

    const std::string strFirst = ToLower(strFirstName);
    if (strThirdName.empty())
    {
        return Crc32(suffix, Crc32Text(strFirst, uStartValue));
    }
    const std::uint32_t uStart = Crc32Text(strFirst, uStartValue) ^ uStartValue;
    return Crc32(suffix, Crc32Text(ToLower(strThirdName), uStart));
}

} // namespace amber::formats
