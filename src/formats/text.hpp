/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text.hpp
 * Purpose: Small text helpers shared by the formats, the tools and the viewer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace amber::formats
{

// Only A to Z are changed, so that UTF-8 text stays intact.
inline char ToLower(char cCharacter)
{
    return cCharacter >= 'A' && cCharacter <= 'Z' ? static_cast<char>(cCharacter - 'A' + 'a') : cCharacter;
}

inline std::string ToLower(std::string_view strText)
{
    std::string strResult(strText);
    for (char& cCharacter : strResult)
    {
        cCharacter = ToLower(cCharacter);
    }
    return strResult;
}

// Whether a byte of UTF-8 text continues a character, so that the text must not
// be split before it.
inline bool IsInsideCharacter(char cCharacter)
{
    return (static_cast<unsigned char>(cCharacter) & 0xC0U) == 0x80U;
}

// Compares like ToLower, without building new texts.
inline bool EqualsIgnoringCase(std::string_view strA, std::string_view strB)
{
    return strA.size() == strB.size() && std::equal(strA.begin(), strA.end(), strB.begin(),
                                                    [](char cA, char cB) { return ToLower(cA) == ToLower(cB); });
}

// Order like ToLower, for sorting names: true if strA comes before strB.
inline bool LessIgnoringCase(std::string_view strA, std::string_view strB)
{
    return std::lexicographical_compare(strA.begin(), strA.end(), strB.begin(), strB.end(),
                                        [](char cA, char cB) { return ToLower(cA) < ToLower(cB); });
}

// -1, 0 or 1 like a three-way comparison, in the order of LessIgnoringCase.
inline int CompareIgnoringCase(std::string_view strA, std::string_view strB)
{
    if (LessIgnoringCase(strA, strB))
    {
        return -1;
    }
    return LessIgnoringCase(strB, strA) ? 1 : 0;
}

// True if strNeedle appears in strText, compared like ToLower. An empty needle
// is found everywhere.
inline bool ContainsIgnoringCase(std::string_view strText, std::string_view strNeedle)
{
    return std::search(strText.begin(), strText.end(), strNeedle.begin(), strNeedle.end(),
                       [](char cA, char cB) { return ToLower(cA) == ToLower(cB); }) != strText.end() ||
           strNeedle.empty();
}

// Reads strText as a whole as a number of the type T, with a point for the
// decimals. iBase counts for integers only. Returns false for anything else and
// then leaves value as it is.
template <typename T> bool ParseNumber(std::string_view strText, T& value, int iBase = 10)
{
    if (strText.empty())
    {
        return false;
    }
    // from_chars takes the end, so the text needs no terminating zero.
    const char* pBegin = &strText.front();
    const char* pEnd = pBegin + strText.size();
    T parsed{};
    std::from_chars_result result{};
    if constexpr (std::is_floating_point_v<T>)
    {
        result = std::from_chars(pBegin, pEnd, parsed);
    }
    else
    {
        result = std::from_chars(pBegin, pEnd, parsed, iBase);
    }
    if (result.ec != std::errc() || result.ptr != pEnd)
    {
        return false;
    }
    value = parsed;
    return true;
}

// Adds the character with the number uCode, up to 0x10FFFF, in UTF-8.
inline void AppendUtf8(std::string& strText, std::uint32_t uCode)
{
    if (uCode < 0x80)
    {
        strText += static_cast<char>(uCode);
        return;
    }
    if (uCode < 0x800)
    {
        strText += static_cast<char>(0xC0U | (uCode >> 6U));
    }
    else
    {
        if (uCode < 0x10000)
        {
            strText += static_cast<char>(0xE0U | (uCode >> 12U));
        }
        else
        {
            strText += static_cast<char>(0xF0U | (uCode >> 18U));
            strText += static_cast<char>(0x80U | ((uCode >> 12U) & 0x3FU));
        }
        strText += static_cast<char>(0x80U | ((uCode >> 6U) & 0x3FU));
    }
    strText += static_cast<char>(0x80U | (uCode & 0x3FU));
}

// Halves of a pair that stand alone become U+FFFD.
inline std::string Utf16ToUtf8(std::u16string_view strText)
{
    constexpr std::uint32_t REPLACEMENT = 0xFFFD;
    std::string strResult;
    strResult.reserve(strText.size());
    for (std::size_t i = 0; i < strText.size(); ++i)
    {
        std::uint32_t uCode = strText[i];
        if (uCode >= 0xD800 && uCode < 0xE000)
        {
            const std::uint32_t uNext = i + 1 < strText.size() ? strText[i + 1] : 0U;
            if (uCode < 0xDC00 && uNext >= 0xDC00 && uNext < 0xE000)
            {
                uCode = 0x10000 + ((uCode - 0xD800) << 10U) + (uNext - 0xDC00);
                ++i;
            }
            else
            {
                uCode = REPLACEMENT;
            }
        }
        AppendUtf8(strResult, uCode);
    }
    return strResult;
}

// The texts of the game files use the Windows code page 1252, which differs
// from Latin-1 in 0x80 to 0x9F. Bytes that code page leaves unused keep their
// value as a code point.
inline std::string Windows1252ToUtf8(std::string_view strText)
{
    constexpr std::array<std::uint16_t, 32> HIGH_CONTROLS = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
        0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
        0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
    constexpr std::uint32_t FIRST_CONTROL = 0x80;
    std::string strResult;
    strResult.reserve(strText.size());
    for (const char cCharacter : strText)
    {
        std::uint32_t uCode = static_cast<unsigned char>(cCharacter);
        if (uCode >= FIRST_CONTROL && uCode < FIRST_CONTROL + HIGH_CONTROLS.size())
        {
            uCode = HIGH_CONTROLS[uCode - FIRST_CONTROL];
        }
        AppendUtf8(strResult, uCode);
    }
    return strResult;
}

} // namespace amber::formats
