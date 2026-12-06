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
#include <string>
#include <string_view>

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

} // namespace amber::formats
