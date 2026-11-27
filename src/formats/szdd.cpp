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

// The format starts writing 16 bytes before the end of a window of spaces.
constexpr std::size_t WINDOW_START = 4096 - 16;
constexpr std::uint8_t WINDOW_FILL = 0x20;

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

    auto output = UnpackLzss(data.subspan(HEADER_SIZE), uExpected, {WINDOW_START, WINDOW_FILL});
    if (!output)
    {
        strError = "SZDD data ends too early";
    }
    return output;
}

} // namespace amber::formats
