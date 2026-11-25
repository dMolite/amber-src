/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    szdd.cpp
 * Purpose: SZDD decompression: LZSS with a 4 KiB window.
 * Source:  General knowledge of the standard, see szdd.hpp
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/szdd.hpp"

#include "formats/binary_read.hpp"

#include <algorithm>
#include <array>

namespace amber::formats
{

namespace
{

// 8 bytes signature, 1 byte mode, 1 byte last file name character, 4 bytes size.
constexpr std::array<std::uint8_t, 8> SIGNATURE = {'S', 'Z', 'D', 'D', 0x88, 0xF0, 0x27, 0x33};
constexpr std::size_t HEADER_SIZE = 14;
constexpr std::uint8_t MODE_LZSS = 'A';

constexpr std::size_t WINDOW_SIZE = 4096;
constexpr std::size_t WINDOW_MASK = WINDOW_SIZE - 1;
// The format starts writing 16 bytes before the end of a window of spaces.
constexpr std::size_t WINDOW_START = WINDOW_SIZE - 16;
constexpr std::uint8_t WINDOW_FILL = 0x20;
constexpr std::size_t MIN_MATCH = 3;

} // namespace

bool IsSzdd(std::span<const std::uint8_t> data)
{
    return data.size() >= SIGNATURE.size() && std::equal(SIGNATURE.begin(), SIGNATURE.end(), data.begin());
}

std::optional<std::vector<std::uint8_t>> UnpackSzdd(std::span<const std::uint8_t> data, std::string& strError)
{
    if (data.size() < HEADER_SIZE || !IsSzdd(data))
    {
        strError = "not an SZDD file";
        return std::nullopt;
    }
    if (data[8] != MODE_LZSS)
    {
        strError = "unknown SZDD compression mode";
        return std::nullopt;
    }
    const std::size_t uExpected = ReadU32(data, 10);
    if (uExpected > MAX_UNPACKED_SIZE)
    {
        strError = "SZDD unpacked size is implausibly large";
        return std::nullopt;
    }

    std::array<std::uint8_t, WINDOW_SIZE> window{};
    window.fill(WINDOW_FILL);
    std::size_t uWindowPos = WINDOW_START;

    std::vector<std::uint8_t> vecOutput;
    vecOutput.reserve(uExpected);
    const auto Emit = [&](std::uint8_t uByte)
    {
        vecOutput.push_back(uByte);
        window[uWindowPos] = uByte;
        uWindowPos = (uWindowPos + 1) & WINDOW_MASK;
    };

    std::size_t uPos = HEADER_SIZE;
    while (vecOutput.size() < uExpected && uPos < data.size())
    {
        // One flag byte describes the next 8 items, lowest bit first.
        const unsigned uFlags = data[uPos++];
        for (unsigned uBit = 0; uBit < 8 && vecOutput.size() < uExpected && uPos < data.size(); ++uBit)
        {
            if ((uFlags >> uBit & 1U) != 0)
            {
                Emit(data[uPos++]);
                continue;
            }

            if (uPos + 1 >= data.size())
            {
                uPos = data.size();
                break;
            }
            // Two bytes: 12 bit window position and 4 bit length.
            const std::size_t uLow = data[uPos++];
            const std::size_t uHigh = data[uPos++];
            const std::size_t uStart = uLow | (uHigh & 0xF0U) << 4U;
            const std::size_t uLength = (uHigh & 0x0FU) + MIN_MATCH;
            // Byte by byte, because a match may read what it has just written.
            for (std::size_t i = 0; i < uLength && vecOutput.size() < uExpected; ++i)
            {
                Emit(window[(uStart + i) & WINDOW_MASK]);
            }
        }
    }

    if (vecOutput.size() != uExpected)
    {
        strError = "SZDD data ends too early";
        return std::nullopt;
    }
    return vecOutput;
}

} // namespace amber::formats
