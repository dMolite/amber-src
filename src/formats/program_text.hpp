/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    program_text.hpp
 * Purpose: Reads the texts that a Windows program holds as resources.
 * Source:  Microsoft, PE Format and STRINGTABLE resource (public standard)
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace amber::formats
{

// The text with this number in the string tables of the program (.exe) in data,
// in UTF-8 and in the first language that has it. Nothing without such a text
// or if data is no program. Only the texts are read, no code.
std::optional<std::string> ReadProgramText(std::span<const std::uint8_t> data, std::uint32_t uNumber);

} // namespace amber::formats
