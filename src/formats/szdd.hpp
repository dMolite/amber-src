/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    szdd.hpp
 * Purpose: Unpacks data compressed in Microsoft's SZDD format (the format of
 *          COMPRESS.EXE), a general standard that the game uses for some files.
 * Source:  General knowledge of the standard; its use by the game is described
 *          in docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/lzss.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

// True if the data starts with the SZDD signature.
bool IsSzdd(std::span<const std::uint8_t> data);

// Returns the unpacked data, or nothing and a reason in strError.
std::optional<std::vector<std::uint8_t>> UnpackSzdd(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
