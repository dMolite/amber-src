/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_line_test.cpp
 * Purpose: Tests of splitting a console line into words.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/console_line.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using amber::LastConsoleWord;
using amber::QuoteConsoleWord;
using amber::SplitConsoleLine;
using Words = std::vector<std::string>;

TEST_CASE("spaces and tabs separate the words of a console line")
{
    CHECK(SplitConsoleLine("r_fog 0") == Words{"r_fog", "0"});
    CHECK(SplitConsoleLine("  setpos\t1  -2.5 3 ") == Words{"setpos", "1", "-2.5", "3"});
    CHECK(SplitConsoleLine("") == Words{});
    CHECK(SplitConsoleLine(" \t ") == Words{});
}

TEST_CASE("quotation marks keep spaces in a word")
{
    CHECK(SplitConsoleLine("select \"Trig Start\" now") == Words{"select", "Trig Start", "now"});
    CHECK(SplitConsoleLine("map C:\\\"My Games\"\\as.grf") == Words{"map", "C:\\My Games\\as.grf"});
    CHECK(SplitConsoleLine("name \"\"") == Words{"name", ""});
}

TEST_CASE("a quotation mark that is not closed is refused")
{
    CHECK_FALSE(SplitConsoleLine("echo \"open"));
    CHECK_FALSE(SplitConsoleLine("\""));
}

TEST_CASE("semicolons and slashes are ordinary characters")
{
    CHECK(SplitConsoleLine("echo a;b // c") == Words{"echo", "a;b", "//", "c"});
}

TEST_CASE("the last word of a console line is found with its quotation mark")
{
    CHECK(LastConsoleWord("") == 0);
    CHECK(LastConsoleWord("r_f") == 0);
    CHECK(LastConsoleWord("r_fog ") == 6);
    CHECK(LastConsoleWord("select \"Trig St") == 7);
    CHECK(LastConsoleWord("select \"Trig Start\" no") == 20);
}

TEST_CASE("a word is quoted only if it would be split")
{
    CHECK(QuoteConsoleWord("Trig") == "Trig");
    CHECK(QuoteConsoleWord("Trig Start") == "\"Trig Start\"");
    CHECK(QuoteConsoleWord("") == "\"\"");
    CHECK(SplitConsoleLine(QuoteConsoleWord("Trig\tStart")) == Words{"Trig\tStart"});
}
