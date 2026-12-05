/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hex_dump.hpp
 * Purpose: Bytes as lines of a hex dump: offset, 16 bytes in hexadecimal and
 *          the same bytes as text. Used by the hex view of the explorer, line
 *          by line, and for copying a whole block.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace amber::toolkit
{

inline constexpr std::size_t HEX_BYTES_PER_LINE = 16;

// One line of the dump, in three parts so that each can have its own colour.
// The last line is padded, so the text part starts at the same column.
struct SHexLine
{
    // Offset of the first byte, eight hex digits: "00000010".
    std::string strOffset;
    // "4D 61 79 61 6E 48 65 61  64 2D 30 30 ..." with a wider gap after the
    // eighth byte.
    std::string strHex;
    // Printable ASCII as it is, every other byte as '.'.
    std::string strText;
};

// Number of lines for uSize bytes; 0 for none.
std::size_t HexLineCount(std::size_t uSize);

// Line uLine of the dump of data; empty parts past the end.
SHexLine FormatHexLine(std::span<const std::uint8_t> data, std::size_t uLine);

// The whole dump, one "offset  hex  text" line per 16 bytes.
std::string FormatHexDump(std::span<const std::uint8_t> data);

} // namespace amber::toolkit
