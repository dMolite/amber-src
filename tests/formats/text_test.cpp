/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text_test.cpp
 * Purpose: Tests of the text helpers.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/text.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>

TEST_CASE("ToLower changes only ASCII letters")
{
    CHECK(amber::formats::ToLower("AbC-9_Ä") == "abc-9_Ä");
    CHECK(amber::formats::ToLower("").empty());
    CHECK(amber::formats::ToLower("Map\\AS\\Rock.BMP") == "map\\as\\rock.bmp");
    CHECK(amber::formats::ToLower('Q') == 'q');
    CHECK(amber::formats::ToLower('7') == '7');
}

TEST_CASE("EqualsIgnoringCase compares like ToLower")
{
    CHECK(amber::formats::EqualsIgnoringCase("TestScene.GRF", "testscene.grf"));
    CHECK(amber::formats::EqualsIgnoringCase("", ""));
    CHECK_FALSE(amber::formats::EqualsIgnoringCase("as.grf", "as2.grf"));
    CHECK_FALSE(amber::formats::EqualsIgnoringCase("Ä", "ä"));
}

TEST_CASE("LessIgnoringCase orders like ToLower")
{
    using amber::formats::LessIgnoringCase;
    CHECK(LessIgnoringCase("apple", "Banana"));
    CHECK_FALSE(LessIgnoringCase("Banana", "apple"));
    // Equal apart from case: neither comes first.
    CHECK_FALSE(LessIgnoringCase("Rock", "rock"));
    CHECK_FALSE(LessIgnoringCase("rock", "Rock"));
    // A shorter text comes before a longer one that starts with it.
    CHECK(LessIgnoringCase("Rock", "rock01"));
    CHECK(LessIgnoringCase("", "a"));
}

TEST_CASE("CompareIgnoringCase gives the order of LessIgnoringCase")
{
    using amber::formats::CompareIgnoringCase;
    CHECK(CompareIgnoringCase("apple", "Banana") == -1);
    CHECK(CompareIgnoringCase("Banana", "apple") == 1);
    CHECK(CompareIgnoringCase("Rock", "rock") == 0);
}

TEST_CASE("ContainsIgnoringCase finds a part like ToLower")
{
    using amber::formats::ContainsIgnoringCase;
    CHECK(ContainsIgnoringCase("SMayanHead-00", "mayan"));
    CHECK(ContainsIgnoringCase("SMayanHead-00", "HEAD-00"));
    CHECK(ContainsIgnoringCase("SMayanHead-00", ""));
    CHECK(ContainsIgnoringCase("", ""));
    CHECK_FALSE(ContainsIgnoringCase("SMayanHead-00", "tree"));
    CHECK_FALSE(ContainsIgnoringCase("", "a"));
}

TEST_CASE("ParseNumber reads a whole text or nothing")
{
    using amber::formats::ParseNumber;
    std::uint32_t uValue = 7;
    CHECK(ParseNumber("42", uValue));
    CHECK(uValue == 42);
    CHECK(ParseNumber("BEC4a0f1", uValue, 16));
    CHECK(uValue == 0xBEC4A0F1);
    float flValue = 7.0F;
    CHECK(ParseNumber("-2.5", flValue));
    CHECK(flValue == -2.5F);
    for (const char* szText : {"", "12x", " 1", "1 ", "57,3", "x"})
    {
        CAPTURE(szText);
        uValue = 7;
        flValue = 7.0F;
        CHECK_FALSE(ParseNumber(szText, uValue));
        CHECK_FALSE(ParseNumber(szText, flValue));
        CHECK(uValue == 7);
        CHECK(flValue == 7.0F);
    }
    CHECK_FALSE(ParseNumber("-1", uValue));
    CHECK_FALSE(ParseNumber("99999999999", uValue));
}

TEST_CASE("Windows1252ToUtf8 converts the code page of the game files")
{
    using amber::formats::Windows1252ToUtf8;
    CHECK(Windows1252ToUtf8("Watch the corners") == "Watch the corners");
    // An apostrophe and a dash of the code page, and a letter of Latin-1.
    CHECK(Windows1252ToUtf8("It\x92s \x96 gr\xFCn") == "It\xE2\x80\x99s \xE2\x80\x93 gr\xC3\xBCn");
    // Unused in the code page: the byte becomes the code point of the same value.
    CHECK(Windows1252ToUtf8("\x81") == "\xC2\x81");
}

TEST_CASE("Utf16ToUtf8 converts pairs and replaces halves of them")
{
    using amber::formats::Utf16ToUtf8;
    CHECK(Utf16ToUtf8(u"It\u2019s gr\u00FCn \U0001F996") == "It\xE2\x80\x99s gr\xC3\xBCn \xF0\x9F\xA6\x96");
    const std::u16string strHalves{0xD83E, u'a', 0xDD96};
    CHECK(Utf16ToUtf8(strHalves) == "\xEF\xBF\xBD"
                                    "a\xEF\xBF\xBD");
}

TEST_CASE("IsInsideCharacter finds the bytes a character goes on with")
{
    const std::string_view strText = "a\xC3\xBC\xE2\x82\xAC";
    std::string strFound;
    for (const char cCharacter : strText)
    {
        strFound += amber::formats::IsInsideCharacter(cCharacter) ? '+' : '.';
    }
    CHECK(strFound == "..+.++");
}
