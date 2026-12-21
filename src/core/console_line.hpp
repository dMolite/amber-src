/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_line.hpp
 * Purpose: Splits a line typed into the developer console into its words.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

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

} // namespace amber
