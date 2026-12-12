/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    szdd.cpp
 * Purpose: SZDD compression and decompression: LZSS with a 4 KiB window.
 * Source:  General knowledge of the standard, see szdd.hpp
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/szdd.hpp"

#include "formats/binary_read.hpp"
#include "formats/binary_write.hpp"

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

std::optional<std::vector<std::uint8_t>> UnpackSzdd(std::span<const std::uint8_t> data, std::string& strError,
                                                    CProgress* pProgress)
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

    auto output = UnpackLzss(data.subspan(HEADER_SIZE), uExpected, {WINDOW_START, WINDOW_FILL}, pProgress);
    if (!output)
    {
        strError = IsCanceled(pProgress) ? std::string(CANCELED) : "SZDD data ends too early";
    }
    return output;
}

std::optional<std::vector<std::uint8_t>> PackSzdd(std::span<const std::uint8_t> data, std::string& strError)
{
    if (data.size() > MAX_UNPACKED_SIZE)
    {
        strError = "data is too large for SZDD";
        return std::nullopt;
    }
    auto stream = PackLzss(data, {WINDOW_START, WINDOW_FILL});
    if (!stream)
    {
        strError = "SZDD window setup does not fit the packer";
        return std::nullopt;
    }

    std::vector<std::uint8_t> vecOutput(SIGNATURE.begin(), SIGNATURE.end());
    vecOutput.reserve(HEADER_SIZE + stream->size());
    vecOutput.push_back(MODE_LZSS);
    // The last character of the original file name, all game files have 0.
    vecOutput.push_back(0);
    AppendU32(vecOutput, static_cast<std::uint32_t>(data.size()));
    vecOutput.insert(vecOutput.end(), stream->begin(), stream->end());
    return vecOutput;
}

} // namespace amber::formats
