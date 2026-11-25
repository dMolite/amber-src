/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    szdd_test.cpp
 * Purpose: Tests of the SZDD decompression with hand-made data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/szdd.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <string>

namespace
{

std::vector<std::uint8_t> MakeSzdd(std::uint32_t uUnpackedSize, const std::vector<std::uint8_t>& vecStream)
{
    std::vector<std::uint8_t> vecData = {'S', 'Z', 'D', 'D', 0x88, 0xF0, 0x27, 0x33, 'A', 0};
    amber::tests::AppendU32(vecData, uUnpackedSize);
    vecData.insert(vecData.end(), vecStream.begin(), vecStream.end());
    return vecData;
}

std::string Unpack(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    const auto result = amber::formats::UnpackSzdd(vecData, strError);
    return result ? std::string(result->begin(), result->end()) : "error: " + strError;
}

} // namespace

TEST_CASE("SZDD copies literals")
{
    CHECK(Unpack(MakeSzdd(3, {0x07, 'a', 'b', 'c'})) == "abc");
}

TEST_CASE("SZDD repeats data it has just written")
{
    // Three literals land at window position 0xFF0. The match starts there with
    // length 9 and therefore overlaps its own output.
    CHECK(Unpack(MakeSzdd(12, {0x07, 'a', 'b', 'c', 0xF0, 0xF6})) == "abcabcabcabc");
}

TEST_CASE("SZDD window is prefilled with spaces")
{
    CHECK(Unpack(MakeSzdd(3, {0x00, 0x00, 0x00})) == "   ");
}

TEST_CASE("SZDD never writes more than the announced size")
{
    CHECK(Unpack(MakeSzdd(2, {0x00, 0x00, 0x0F})) == "  ");
}

TEST_CASE("SZDD rejects damaged data")
{
    CHECK(Unpack({'S', 'Z', 'D', 'D'}) == "error: not an SZDD file");
    CHECK(Unpack(MakeSzdd(4, {0x07, 'a', 'b', 'c'})) == "error: SZDD data ends too early");
    CHECK(Unpack(MakeSzdd(3, {0x00, 0x00})) == "error: SZDD data ends too early");
    CHECK(Unpack(MakeSzdd(0xFFFFFFFF, {})) == "error: SZDD unpacked size is implausibly large");

    auto vecData = MakeSzdd(1, {0x01, 'a'});
    vecData[8] = 'B';
    CHECK(Unpack(vecData) == "error: unknown SZDD compression mode");
}
