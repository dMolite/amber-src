/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_line.hpp
 * Purpose: Splits a line typed into the developer console into its words, and
 *          finds and writes single ones to complete them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace amber
{

// Spaces and tabs separate the words, except between double quotes, which are
// left out of the words. "" is an empty word. There is no escape character, so
// paths with backslashes stay as typed. Returns nothing if a quote is not
// closed.
std::optional<std::vector<std::string>> SplitConsoleLine(std::string_view strLine);

// Where the last word begins, with its quote. This is the end of the line if a
// new word would begin there.
std::size_t LastConsoleWord(std::string_view strLine);

// The word as it has to be typed: in quotes if it would be split otherwise.
std::string QuoteConsoleWord(std::string_view strWord);

} // namespace amber
