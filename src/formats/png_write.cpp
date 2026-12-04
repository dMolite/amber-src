/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    png_write.cpp
 * Purpose: PNG output with a zlib stream of stored (uncompressed) blocks.
 * Source:  General knowledge of the formats, see png_write.hpp
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/png_write.hpp"

#include "formats/crc32.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace amber::formats
{

namespace
{

constexpr std::array<std::uint8_t, 8> SIGNATURE = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
constexpr std::size_t BYTES_PER_PIXEL = 4;
// A stored deflate block holds at most this many bytes.
constexpr std::size_t MAX_STORED_BLOCK = 65535;
constexpr std::uint32_t ADLER_MODULUS = 65521;
// Keeps the sizes far from the limit of 32 bit chunk lengths.
constexpr std::uint64_t MAX_RAW_SIZE = 1ULL << 30;

void AppendU32Big(std::vector<std::uint8_t>& vecOut, std::uint32_t uValue)
{
    vecOut.push_back(static_cast<std::uint8_t>(uValue >> 24U));
    vecOut.push_back(static_cast<std::uint8_t>(uValue >> 16U));
    vecOut.push_back(static_cast<std::uint8_t>(uValue >> 8U));
    vecOut.push_back(static_cast<std::uint8_t>(uValue));
}

void AppendChunk(std::vector<std::uint8_t>& vecOut, const char (&szType)[5], std::span<const std::uint8_t> data)
{
    AppendU32Big(vecOut, static_cast<std::uint32_t>(data.size()));
    const std::size_t uTypeStart = vecOut.size();
    vecOut.insert(vecOut.end(), szType, szType + 4);
    vecOut.insert(vecOut.end(), data.begin(), data.end());
    AppendU32Big(vecOut, Crc32({vecOut.data() + uTypeStart, vecOut.size() - uTypeStart}));
}

std::uint32_t Adler32(std::span<const std::uint8_t> data)
{
    std::uint32_t uA = 1;
    std::uint32_t uB = 0;
    for (const std::uint8_t uByte : data)
    {
        uA = (uA + uByte) % ADLER_MODULUS;
        uB = (uB + uA) % ADLER_MODULUS;
    }
    return (uB << 16U) | uA;
}

// zlib header, stored blocks, Adler checksum.
std::vector<std::uint8_t> MakeStoredZlib(std::span<const std::uint8_t> raw)
{
    std::vector<std::uint8_t> vecOut = {0x78, 0x01};
    std::size_t uPosition = 0;
    do
    {
        const std::size_t uLength = std::min(MAX_STORED_BLOCK, raw.size() - uPosition);
        const bool bLast = uPosition + uLength == raw.size();
        vecOut.push_back(bLast ? 1 : 0);
        vecOut.push_back(static_cast<std::uint8_t>(uLength));
        vecOut.push_back(static_cast<std::uint8_t>(uLength >> 8U));
        vecOut.push_back(static_cast<std::uint8_t>(~uLength));
        vecOut.push_back(static_cast<std::uint8_t>(~uLength >> 8U));
        vecOut.insert(vecOut.end(), raw.begin() + static_cast<std::ptrdiff_t>(uPosition),
                      raw.begin() + static_cast<std::ptrdiff_t>(uPosition + uLength));
        uPosition += uLength;
    } while (uPosition < raw.size());
    AppendU32Big(vecOut, Adler32(raw));
    return vecOut;
}

} // namespace

std::optional<std::vector<std::uint8_t>> BuildPng(std::uint32_t uWidth, std::uint32_t uHeight,
                                                  std::span<const std::uint8_t> rgba)
{
    const std::uint64_t uRowBytes = static_cast<std::uint64_t>(uWidth) * BYTES_PER_PIXEL;
    if (uWidth == 0 || uHeight == 0 || rgba.size() != uRowBytes * uHeight || (uRowBytes + 1) * uHeight > MAX_RAW_SIZE)
    {
        return std::nullopt;
    }

    // Every row starts with its filter type, 0 for none.
    std::vector<std::uint8_t> vecRaw;
    vecRaw.reserve(static_cast<std::size_t>((uRowBytes + 1) * uHeight));
    for (std::uint32_t uRow = 0; uRow < uHeight; ++uRow)
    {
        vecRaw.push_back(0);
        const auto itRow = rgba.begin() + static_cast<std::ptrdiff_t>(uRow * uRowBytes);
        vecRaw.insert(vecRaw.end(), itRow, itRow + static_cast<std::ptrdiff_t>(uRowBytes));
    }

    std::vector<std::uint8_t> vecHeader;
    AppendU32Big(vecHeader, uWidth);
    AppendU32Big(vecHeader, uHeight);
    // 8 bit, colour type 6 (RGBA), default compression and filter, no interlace.
    vecHeader.insert(vecHeader.end(), {8, 6, 0, 0, 0});

    std::vector<std::uint8_t> vecPng(SIGNATURE.begin(), SIGNATURE.end());
    AppendChunk(vecPng, "IHDR", vecHeader);
    AppendChunk(vecPng, "IDAT", MakeStoredZlib(vecRaw));
    AppendChunk(vecPng, "IEND", {});
    return vecPng;
}

} // namespace amber::formats
