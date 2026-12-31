/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    program_text_test.cpp
 * Purpose: Tests of the texts in a Windows program.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/program_text.hpp"

#include "support/program_file.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

using amber::formats::ReadProgramText;
using amber::tests::MakeProgram;

TEST_CASE("a text of a program is found by its number")
{
    for (const bool b64Bit : {false, true})
    {
        const std::vector<std::uint8_t> vecData = MakeProgram(18101, u"F\u00FCr dich", b64Bit);
        CHECK(ReadProgramText(vecData, 18101) == "F\xC3\xBCr dich");
        // Empty in the same block, and in a block that is not there.
        CHECK_FALSE(ReadProgramText(vecData, 18102).has_value());
        CHECK_FALSE(ReadProgramText(vecData, 100).has_value());
    }
}

TEST_CASE("a broken program has no texts and does no harm")
{
    CHECK_FALSE(ReadProgramText({}, 1).has_value());
    CHECK_FALSE(ReadProgramText(std::vector<std::uint8_t>(1000, 0xFF), 1).has_value());
    const std::vector<std::uint8_t> vecData = MakeProgram(5, u"Text");
    for (std::size_t uSize = 0; uSize < 0x300 + 12 + 8; ++uSize)
    {
        CHECK_FALSE(ReadProgramText(std::span(vecData).first(uSize), 5).has_value());
    }
    // Any single byte may be wrong; the result does not matter here.
    for (std::size_t i = 0; i < vecData.size(); ++i)
    {
        std::vector<std::uint8_t> vecBroken = vecData;
        vecBroken[i] = 0xFF;
        (void)ReadProgramText(vecBroken, 5);
    }
}
