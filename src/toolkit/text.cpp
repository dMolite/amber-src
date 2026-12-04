/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text.cpp
 * Purpose: Small text helpers, see text.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/text.hpp"

namespace amber::toolkit
{

std::string ToLower(std::string_view strText)
{
    std::string strResult(strText);
    for (char& c : strResult)
    {
        if (c >= 'A' && c <= 'Z')
        {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return strResult;
}

} // namespace amber::toolkit
