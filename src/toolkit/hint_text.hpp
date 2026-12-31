/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hint_text.hpp
 * Purpose: Finds the texts of the hints, which are in the program of the game.
 * Source:  Our own analysis of the game, see docs/formats/triggers.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace amber::toolkit
{

// The programs of the game that may belong to the level: program if it is set,
// else trespass.exe and then other versions of it, in the folder of the level,
// in the one above, in game and in the one above that.
std::vector<std::filesystem::path> FindGamePrograms(const std::filesystem::path& level,
                                                    const std::filesystem::path& game,
                                                    const std::filesystem::path& program);

// The text of the hint with this HintID, in UTF-8, from the first program that
// has it. Nothing without one.
std::optional<std::string> ReadHintText(const std::vector<std::filesystem::path>& vecPrograms, std::int32_t iHint);

} // namespace amber::toolkit
