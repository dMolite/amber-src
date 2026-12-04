/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text.hpp
 * Purpose: Small text helpers shared by the formats, the tools and the viewer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <string>
#include <string_view>

namespace amber::formats
{

// Only A to Z are changed, so that UTF-8 text stays intact.
inline std::string ToLower(std::string_view strText)
{
    std::string strResult(strText);
    for (char& cCharacter : strResult)
    {
        if (cCharacter >= 'A' && cCharacter <= 'Z')
        {
            cCharacter = static_cast<char>(cCharacter - 'A' + 'a');
        }
    }
    return strResult;
}

} // namespace amber::formats
