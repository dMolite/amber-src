/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    lzss.cpp
 * Purpose: LZSS decompression with a 4 KiB window.
 * Source:  General knowledge of the method, see lzss.hpp
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/lzss.hpp"

#include <array>

namespace amber::formats
{

namespace
{

constexpr std::size_t WINDOW_SIZE = 4096;
constexpr std::size_t WINDOW_MASK = WINDOW_SIZE - 1;
constexpr std::size_t MIN_MATCH = 3;

} // namespace

std::optional<std::vector<std::uint8_t>> UnpackLzss(std::span<const std::uint8_t> stream, std::size_t uExpected,
                                                    SLzssWindow windowSetup)
{
    std::array<std::uint8_t, WINDOW_SIZE> window{};
    window.fill(windowSetup.uFill);
    std::size_t uWindowPos = windowSetup.uStart & WINDOW_MASK;

    std::vector<std::uint8_t> vecOutput;
    vecOutput.reserve(uExpected);
    const auto Emit = [&](std::uint8_t uByte)
    {
        vecOutput.push_back(uByte);
        window[uWindowPos] = uByte;
        uWindowPos = (uWindowPos + 1) & WINDOW_MASK;
    };

    std::size_t uPos = 0;
    while (vecOutput.size() < uExpected && uPos < stream.size())
    {
        // One flag byte describes the next 8 items, lowest bit first.
        const unsigned uFlags = stream[uPos++];
        for (unsigned uBit = 0; uBit < 8 && vecOutput.size() < uExpected && uPos < stream.size(); ++uBit)
        {
            if ((uFlags >> uBit & 1U) != 0)
            {
                Emit(stream[uPos++]);
                continue;
            }

            if (uPos + 1 >= stream.size())
            {
                uPos = stream.size();
                break;
            }
            // Two bytes: 12 bit window position and 4 bit length.
            const std::size_t uLow = stream[uPos++];
            const std::size_t uHigh = stream[uPos++];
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
        return std::nullopt;
    }
    return vecOutput;
}

} // namespace amber::formats
