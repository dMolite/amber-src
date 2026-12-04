/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    png_write_test.cpp
 * Purpose: Tests of the PNG writer: the file is taken apart again and every
 *          checksum and the pixels are compared.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/crc32.hpp"
#include "formats/png_write.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <string>

namespace
{

std::uint32_t ReadBig(const std::vector<std::uint8_t>& vecData, std::size_t uPosition)
{
    return (static_cast<std::uint32_t>(vecData.at(uPosition)) << 24U) |
           (static_cast<std::uint32_t>(vecData.at(uPosition + 1)) << 16U) |
           (static_cast<std::uint32_t>(vecData.at(uPosition + 2)) << 8U) |
           static_cast<std::uint32_t>(vecData.at(uPosition + 3));
}

struct SPngParts
{
    std::uint32_t uWidth = 0;
    std::uint32_t uHeight = 0;
    std::string strChunks;
    std::vector<std::uint8_t> vecIdat;
    bool bChecksumsMatch = true;
};

// Splits the file into chunks and checks the CRC of each.
SPngParts SplitPng(const std::vector<std::uint8_t>& vecPng)
{
    SPngParts parts;
    std::size_t uPosition = 8;
    while (uPosition < vecPng.size())
    {
        const std::uint32_t uLength = ReadBig(vecPng, uPosition);
        const std::string strType(vecPng.begin() + static_cast<std::ptrdiff_t>(uPosition + 4),
                                  vecPng.begin() + static_cast<std::ptrdiff_t>(uPosition + 8));
        const auto itData = vecPng.begin() + static_cast<std::ptrdiff_t>(uPosition + 8);
        const std::uint32_t uCrc =
            amber::formats::Crc32({&vecPng[uPosition + 4], static_cast<std::size_t>(uLength) + 4});
        if (uCrc != ReadBig(vecPng, uPosition + 8 + uLength))
        {
            parts.bChecksumsMatch = false;
        }
        parts.strChunks += strType + " ";
        if (strType == "IHDR")
        {
            parts.uWidth = ReadBig(vecPng, uPosition + 8);
            parts.uHeight = ReadBig(vecPng, uPosition + 12);
        }
        else if (strType == "IDAT")
        {
            parts.vecIdat.insert(parts.vecIdat.end(), itData, itData + static_cast<std::ptrdiff_t>(uLength));
        }
        uPosition += 12 + static_cast<std::size_t>(uLength);
    }
    return parts;
}

// Joins the stored blocks of a zlib stream and checks the Adler checksum.
// Returns false if the stream does not have the expected structure.
bool InflateStored(const std::vector<std::uint8_t>& vecStream, std::vector<std::uint8_t>& vecRaw)
{
    if (vecStream.size() < 6 || vecStream[0] != 0x78 || ((vecStream[0] << 8U) | vecStream[1]) % 31 != 0)
    {
        return false;
    }
    std::size_t uPosition = 2;
    bool bLast = false;
    while (!bLast)
    {
        if (uPosition + 5 > vecStream.size() || (vecStream[uPosition] & 0xFEU) != 0)
        {
            return false;
        }
        bLast = vecStream[uPosition] == 1;
        const std::size_t uLength =
            vecStream[uPosition + 1] | (static_cast<std::size_t>(vecStream[uPosition + 2]) << 8U);
        const std::size_t uInverse =
            vecStream[uPosition + 3] | (static_cast<std::size_t>(vecStream[uPosition + 4]) << 8U);
        if ((uLength ^ uInverse) != 0xFFFF || uPosition + 5 + uLength + (bLast ? 4 : 0) > vecStream.size())
        {
            return false;
        }
        vecRaw.insert(vecRaw.end(), vecStream.begin() + static_cast<std::ptrdiff_t>(uPosition + 5),
                      vecStream.begin() + static_cast<std::ptrdiff_t>(uPosition + 5 + uLength));
        uPosition += 5 + uLength;
    }
    std::uint32_t uA = 1;
    std::uint32_t uB = 0;
    for (const std::uint8_t uByte : vecRaw)
    {
        uA = (uA + uByte) % 65521;
        uB = (uB + uA) % 65521;
    }
    return uPosition + 4 == vecStream.size() && ReadBig(vecStream, uPosition) == ((uB << 16U) | uA);
}

} // namespace

TEST_CASE("PNG has signature, header, data and end")
{
    const std::vector<std::uint8_t> vecPixels = {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 0, 1, 2, 3, 4};
    const auto png = amber::formats::BuildPng(2, 2, vecPixels);
    REQUIRE(png.has_value());
    const std::vector<std::uint8_t> vecSignature(png->begin(), png->begin() + 8);
    CHECK(vecSignature == std::vector<std::uint8_t>{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A});

    const SPngParts parts = SplitPng(*png);
    CHECK(parts.strChunks == "IHDR IDAT IEND ");
    CHECK(parts.bChecksumsMatch);
    CHECK(parts.uWidth == 2);
    CHECK(parts.uHeight == 2);
    // 8 bit, colour type 6.
    CHECK((*png)[24] == 8);
    CHECK((*png)[25] == 6);
}

TEST_CASE("PNG stores the pixels row by row with filter 0")
{
    const std::vector<std::uint8_t> vecPixels = {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 0, 1, 2, 3, 4};
    const auto png = amber::formats::BuildPng(2, 2, vecPixels);
    REQUIRE(png.has_value());
    std::vector<std::uint8_t> vecRaw;
    REQUIRE(InflateStored(SplitPng(*png).vecIdat, vecRaw));
    const std::vector<std::uint8_t> vecExpected = {0, 255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 0, 255, 0, 1, 2, 3, 4};
    CHECK(vecRaw == vecExpected);
}

TEST_CASE("PNG splits data larger than one stored block")
{
    // 200 x 200 x 4 bytes plus 200 filter bytes is more than 65535.
    std::vector<std::uint8_t> vecPixels(200U * 200U * 4U);
    for (std::size_t i = 0; i < vecPixels.size(); ++i)
    {
        vecPixels[i] = static_cast<std::uint8_t>(i * 7U);
    }
    const auto png = amber::formats::BuildPng(200, 200, vecPixels);
    REQUIRE(png.has_value());
    const SPngParts parts = SplitPng(*png);
    CHECK(parts.bChecksumsMatch);
    std::vector<std::uint8_t> vecRaw;
    REQUIRE(InflateStored(parts.vecIdat, vecRaw));
    REQUIRE(vecRaw.size() == 200U * (800U + 1U));
    bool bSame = true;
    for (std::size_t uRow = 0; uRow < 200; ++uRow)
    {
        bSame = bSame && vecRaw[uRow * 801U] == 0 &&
                std::equal(vecPixels.begin() + static_cast<std::ptrdiff_t>(uRow * 800U),
                           vecPixels.begin() + static_cast<std::ptrdiff_t>((uRow + 1) * 800U),
                           vecRaw.begin() + static_cast<std::ptrdiff_t>(uRow * 801U + 1));
    }
    CHECK(bSame);
}

TEST_CASE("PNG refuses sizes that do not fit the pixels")
{
    const std::vector<std::uint8_t> vecPixels(16, 0);
    CHECK_FALSE(amber::formats::BuildPng(0, 2, vecPixels).has_value());
    CHECK_FALSE(amber::formats::BuildPng(2, 0, vecPixels).has_value());
    CHECK_FALSE(amber::formats::BuildPng(2, 3, vecPixels).has_value());
    CHECK_FALSE(amber::formats::BuildPng(1, 1, vecPixels).has_value());
}
