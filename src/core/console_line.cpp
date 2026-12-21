/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_line.cpp
 * Purpose: Splitting a line of the developer console, see console_line.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/console_line.hpp"

#include <utility>

namespace amber
{

std::optional<std::vector<std::string>> SplitConsoleLine(std::string_view strLine)
{
    std::vector<std::string> vecWords;
    std::string strWord;
    bool bInWord = false;
    bool bQuoted = false;
    for (const char cCharacter : strLine)
    {
        if (cCharacter == '"')
        {
            bQuoted = !bQuoted;
            // Also for "", which has no characters.
            bInWord = true;
        }
        else if (!bQuoted && (cCharacter == ' ' || cCharacter == '\t'))
        {
            if (bInWord)
            {
                vecWords.push_back(std::exchange(strWord, {}));
                bInWord = false;
            }
        }
        else
        {
            strWord += cCharacter;
            bInWord = true;
        }
    }
    if (bQuoted)
    {
        return std::nullopt;
    }
    if (bInWord)
    {
        vecWords.push_back(std::move(strWord));
    }
    return vecWords;
}

} // namespace amber
