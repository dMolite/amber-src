/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_line.cpp
 * Purpose: Splitting a line of the developer console, see console_line.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/console_line.hpp"

#include <algorithm>
#include <utility>

namespace amber
{

namespace
{

bool IsSeparator(char cCharacter)
{
    return cCharacter == ' ' || cCharacter == '\t';
}

} // namespace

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
        else if (!bQuoted && IsSeparator(cCharacter))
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

std::size_t LastConsoleWord(std::string_view strLine)
{
    std::size_t uStart = 0;
    bool bQuoted = false;
    for (std::size_t i = 0; i < strLine.size(); ++i)
    {
        if (strLine[i] == '"')
        {
            bQuoted = !bQuoted;
        }
        else if (!bQuoted && IsSeparator(strLine[i]))
        {
            uStart = i + 1;
        }
    }
    return uStart;
}

std::string QuoteConsoleWord(std::string_view strWord)
{
    std::string strQuoted(strWord);
    if (strWord.empty() || std::ranges::any_of(strWord, IsSeparator))
    {
        strQuoted = '"' + strQuoted + '"';
    }
    return strQuoted;
}

} // namespace amber
