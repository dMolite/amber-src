/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    szdd_test.cpp
 * Purpose: Tests of the SZDD packing and unpacking with hand-made data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/progress.hpp"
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

namespace
{

// Bytes from a small alphabet, so that the packer finds many matches of
// different lengths. Always the same for a given size.
std::vector<std::uint8_t> MakeSample(std::size_t uSize)
{
    std::vector<std::uint8_t> vecData;
    std::uint32_t uState = 12345;
    while (vecData.size() < uSize)
    {
        uState = uState * 1664525U + 1013904223U;
        const std::size_t uRun = (uState >> 8U) % 40;
        const auto uByte = static_cast<std::uint8_t>('a' + (uState >> 24U) % 5);
        for (std::size_t i = 0; i <= uRun && vecData.size() < uSize; ++i)
        {
            const bool bRepeat = ((uState >> 16U) & 1U) != 0;
            vecData.push_back(bRepeat ? uByte : static_cast<std::uint8_t>('a' + i % 3));
        }
    }
    return vecData;
}

std::vector<std::uint8_t> PackedSzdd(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    const auto result = amber::formats::PackSzdd(vecData, strError);
    REQUIRE(result.has_value());
    return *result;
}

} // namespace

TEST_CASE("SZDD packs like the game files")
{
    CHECK(PackedSzdd({'a', 'b', 'c'}) == MakeSzdd(3, {0x07, 'a', 'b', 'c'}));
    // The match overlaps its own output, as in the unpacking test.
    CHECK(PackedSzdd({'a', 'b', 'c', 'a', 'b', 'c', 'a', 'b', 'c', 'a', 'b', 'c'}) ==
          MakeSzdd(12, {0x07, 'a', 'b', 'c', 0xF0, 0xF6}));
    // Spaces are found in the prefilled window, at the first position the
    // search tree offers (0xFE0).
    CHECK(PackedSzdd({' ', ' ', ' '}) == MakeSzdd(3, {0x00, 0xE0, 0xF0}));
    CHECK(Unpack(PackedSzdd({' ', ' ', ' '})) == "   ");
    CHECK(PackedSzdd({}) == MakeSzdd(0, {}));
}

TEST_CASE("SZDD restores what it packed")
{
    for (const std::size_t uSize : {0U, 1U, 2U, 3U, 16U, 17U, 100U, 5000U, 100000U})
    {
        const auto vecData = MakeSample(uSize);
        std::string strError;
        const auto unpacked = amber::formats::UnpackSzdd(PackedSzdd(vecData), strError);
        REQUIRE_MESSAGE(unpacked.has_value(), "size " << uSize << ": " << strError);
        CHECK_MESSAGE(*unpacked == vecData, "size " << uSize);
    }
    // One long run, the longest matches overlap their own output again and again.
    const std::vector<std::uint8_t> vecZeros(10000, 0);
    std::string strError;
    const auto unpacked = amber::formats::UnpackSzdd(PackedSzdd(vecZeros), strError);
    REQUIRE(unpacked.has_value());
    CHECK(*unpacked == vecZeros);
    CHECK(PackedSzdd(vecZeros).size() < vecZeros.size() / 5);
}

TEST_CASE("SZDD tells its progress and stops when canceled")
{
    // Large enough for several reports of the progress.
    const auto vecData = MakeSample(1000000);
    const auto vecPacked = PackedSzdd(vecData);

    amber::formats::CProgress progress;
    progress.Start(1);
    progress.BeginStep("Unpacking");
    progress.BeginPart("Unpacking sample", 0, amber::formats::EProgressUnit::BYTES);
    std::string strError;
    const auto unpacked = amber::formats::UnpackSzdd(vecPacked, strError, &progress);
    REQUIRE(unpacked.has_value());
    CHECK(*unpacked == vecData);
    const amber::formats::SProgressState state = progress.GetState();
    CHECK(state.uTotal == vecData.size());
    CHECK(state.uDone == vecData.size());
    CHECK(state.flFraction == doctest::Approx(1.0F));

    progress.Cancel();
    CHECK_FALSE(amber::formats::UnpackSzdd(vecPacked, strError, &progress).has_value());
    CHECK(strError == std::string(amber::formats::CANCELED));
}

TEST_CASE("LZSS packs for any usable window start")
{
    const auto vecData = MakeSample(20000);
    // The look-ahead is the distance from the start to the end of the window.
    for (const std::size_t uStart : {4078U, 4080U, 4093U})
    {
        const amber::formats::SLzssWindow window = {uStart, 0};
        const auto stream = amber::formats::PackLzss(vecData, window);
        REQUIRE(stream.has_value());
        const auto unpacked = amber::formats::UnpackLzss(*stream, vecData.size(), window);
        REQUIRE(unpacked.has_value());
        CHECK(*unpacked == vecData);
    }
}

TEST_CASE("LZSS packer rejects a window start that leaves no usable look-ahead")
{
    const auto vecData = MakeSample(100);
    CHECK_FALSE(amber::formats::PackLzss(vecData, {0, 0}).has_value());
    CHECK_FALSE(amber::formats::PackLzss(vecData, {4077, 0}).has_value());
    CHECK_FALSE(amber::formats::PackLzss(vecData, {4094, 0}).has_value());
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
