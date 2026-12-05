/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hex_dump_test.cpp
 * Purpose: Tests of the lines of a hex dump.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/hex_dump.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using amber::toolkit::FormatHexDump;
using amber::toolkit::FormatHexLine;
using amber::toolkit::HexLineCount;
using amber::toolkit::SHexLine;

namespace
{

// The bytes 0, 1, 2, ... uCount - 1.
std::vector<std::uint8_t> Counting(std::size_t uCount)
{
    std::vector<std::uint8_t> data(uCount);
    for (std::size_t uIndex = 0; uIndex < uCount; ++uIndex)
    {
        data[uIndex] = static_cast<std::uint8_t>(uIndex);
    }
    return data;
}

} // namespace

TEST_CASE("HexLineCount rounds up to whole lines")
{
    CHECK(HexLineCount(0) == 0);
    CHECK(HexLineCount(1) == 1);
    CHECK(HexLineCount(16) == 1);
    CHECK(HexLineCount(17) == 2);
    CHECK(HexLineCount(388132) == 24259);
}

TEST_CASE("FormatHexLine writes offset, hex and text of a full line")
{
    const std::string strBytes = "SMayanHead-00\x01\x7F\xFF";
    const std::vector<std::uint8_t> data(strBytes.begin(), strBytes.end());
    const SHexLine line = FormatHexLine(data, 0);
    CHECK(line.strOffset == "00000000");
    CHECK(line.strHex == "53 4D 61 79 61 6E 48 65  61 64 2D 30 30 01 7F FF");
    CHECK(line.strText == "SMayanHead-00...");
}

TEST_CASE("FormatHexLine counts the offset in bytes")
{
    const std::vector<std::uint8_t> data = Counting(40);
    const SHexLine line = FormatHexLine(data, 1);
    CHECK(line.strOffset == "00000010");
    CHECK(line.strHex == "10 11 12 13 14 15 16 17  18 19 1A 1B 1C 1D 1E 1F");
}

TEST_CASE("FormatHexLine pads the last line to the full width")
{
    const std::vector<std::uint8_t> data = Counting(20);
    const SHexLine full = FormatHexLine(data, 0);
    const SHexLine last = FormatHexLine(data, 1);
    CHECK(last.strOffset == "00000010");
    CHECK(last.strHex.size() == full.strHex.size());
    CHECK(last.strHex.starts_with("10 11 12 13 "));
    CHECK(last.strHex.find_first_not_of(' ', 11) == std::string::npos);
    CHECK(last.strText == "....");
}

TEST_CASE("FormatHexLine is empty past the end")
{
    const std::vector<std::uint8_t> data = Counting(16);
    const SHexLine line = FormatHexLine(data, 1);
    CHECK(line.strOffset.empty());
    CHECK(line.strHex.empty());
    CHECK(line.strText.empty());
    CHECK(FormatHexLine({}, 0).strHex.empty());
}

TEST_CASE("FormatHexDump joins the lines")
{
    CHECK(FormatHexDump({}).empty());
    const std::string strBytes = "AB";
    const std::vector<std::uint8_t> data(strBytes.begin(), strBytes.end());
    // 14 missing bytes and the wider middle gap, then the gap before the text.
    CHECK(FormatHexDump(data) == "00000000  41 42" + std::string((14 * 3) + 1 + 2, ' ') + "AB\n");
    const std::string strDump = FormatHexDump(Counting(33));
    CHECK(std::count(strDump.begin(), strDump.end(), '\n') == 3);
    CHECK(strDump.starts_with("00000000  00 01 02 03 04 05 06 07  08 09 0A 0B 0C 0D 0E 0F  ................\n"
                              "00000010  10 11"));
    CHECK(strDump.find("00000020  20 ") != std::string::npos);
}
