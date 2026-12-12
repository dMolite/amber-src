/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    lzss.hpp
 * Purpose: LZSS compression and decompression with a 4 KiB window, as used by
 *          two of the file formats. They differ in their headers and in how the
 *          window starts.
 * Source:  General knowledge of the method (the binary tree search of the
 *          public domain LZSS by Haruhiko Okumura); its use by the game is
 *          described in docs/formats/container.md and docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/progress.hpp"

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
// before, or if pProgress is canceled. uExpected must not exceed
// MAX_UNPACKED_SIZE. pProgress, if given, learns uExpected as the size of its
// current part and the bytes unpacked so far.
std::optional<std::vector<std::uint8_t>> UnpackLzss(std::span<const std::uint8_t> stream, std::size_t uExpected,
                                                    SLzssWindow windowSetup, CProgress* pProgress = nullptr);

// Packs the data so that UnpackLzss restores it with the same window setup.
// The window starts a few bytes before its end. That distance is the longest
// match, because the look-ahead fills the rest of the window. The choices are
// those of the packer the game files were made with: the longest match, and
// among equal ones the one found first in a binary search tree. Returns nothing
// if the start leaves less than 3 or more than 18 bytes.
std::optional<std::vector<std::uint8_t>> PackLzss(std::span<const std::uint8_t> data, SLzssWindow windowSetup);

} // namespace amber::formats
