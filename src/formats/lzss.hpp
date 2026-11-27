/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    lzss.hpp
 * Purpose: LZSS decompression with a 4 KiB window, as used by two of the file
 *          formats. They differ in their headers and in how the window starts.
 * Source:  General knowledge of the method; its use by the game is described in
 *          docs/formats/container.md and docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace amber::formats
{

// Larger sizes in a header are treated as damaged data, so that a broken file
// cannot make us allocate gigabytes.
constexpr std::size_t MAX_UNPACKED_SIZE = 256U * 1024U * 1024U;

struct SLzssWindow
{
    // Position the first byte is written to.
    std::size_t uStart;
    // Content of the window before anything is written.
    std::uint8_t uFill;
};

// Unpacks the stream until uExpected bytes exist. Returns nothing if it ends
// before. uExpected must not exceed MAX_UNPACKED_SIZE.
std::optional<std::vector<std::uint8_t>> UnpackLzss(std::span<const std::uint8_t> stream, std::size_t uExpected,
                                                    SLzssWindow windowSetup);

} // namespace amber::formats
