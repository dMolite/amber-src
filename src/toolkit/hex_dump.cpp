/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hex_dump.cpp
 * Purpose: Bytes as lines of a hex dump, see hex_dump.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/hex_dump.hpp"

#include <algorithm>
#include <format>

namespace amber::toolkit
{

namespace
{

constexpr char HEX_DIGITS[] = "0123456789ABCDEF";
// The bytes of a line come in two groups of eight.
constexpr std::size_t GROUP_SIZE = 8;

bool IsPrintable(std::uint8_t uByte)
{
    return uByte >= 0x20 && uByte < 0x7F;
}

} // namespace

std::size_t HexLineCount(std::size_t uSize)
{
    return (uSize + HEX_BYTES_PER_LINE - 1) / HEX_BYTES_PER_LINE;
}

SHexLine FormatHexLine(std::span<const std::uint8_t> data, std::size_t uLine)
{
    SHexLine line;
    const std::size_t uStart = uLine * HEX_BYTES_PER_LINE;
    if (uStart >= data.size())
    {
        return line;
    }
    const std::size_t uCount = std::min(HEX_BYTES_PER_LINE, data.size() - uStart);
    line.strOffset = std::format("{:08X}", uStart);
    line.strHex.reserve(HEX_BYTES_PER_LINE * 3 + 1);
    line.strText.reserve(uCount);
    for (std::size_t uIndex = 0; uIndex < HEX_BYTES_PER_LINE; ++uIndex)
    {
        if (uIndex > 0)
        {
            line.strHex += uIndex == GROUP_SIZE ? "  " : " ";
        }
        if (uIndex < uCount)
        {
            const std::uint8_t uByte = data[uStart + uIndex];
            line.strHex += HEX_DIGITS[uByte >> 4U];
            line.strHex += HEX_DIGITS[uByte & 0x0FU];
            line.strText += IsPrintable(uByte) ? static_cast<char>(uByte) : '.';
        }
        else
        {
            line.strHex += "  ";
        }
    }
    return line;
}

std::string FormatHexDump(std::span<const std::uint8_t> data)
{
    std::string strDump;
    const std::size_t uLines = HexLineCount(data.size());
    // Offset, gap, hex part (48 characters), gap, text and line break.
    strDump.reserve(uLines * (8 + 2 + (HEX_BYTES_PER_LINE * 3) + 2 + HEX_BYTES_PER_LINE));
    for (std::size_t uLine = 0; uLine < uLines; ++uLine)
    {
        const SHexLine line = FormatHexLine(data, uLine);
        strDump += line.strOffset;
        strDump += "  ";
        strDump += line.strHex;
        strDump += "  ";
        strDump += line.strText;
        strDump += '\n';
    }
    return strDump;
}

} // namespace amber::toolkit
