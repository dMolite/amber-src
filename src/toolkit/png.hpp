/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    png.hpp
 * Purpose: Compressed PNG files of RGBA pictures, written by stb_image_write.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace amber::toolkit
{

// A PNG file of 8 bit RGBA pixels, the top row first, without gaps between the
// rows. Pictures without transparency are stored as RGB. Returns nothing if
// the size is 0, does not fit the pixels or is too large to write.
std::optional<std::vector<std::uint8_t>> BuildPng(std::uint32_t uWidth, std::uint32_t uHeight,
                                                  std::span<const std::uint8_t> rgba);

} // namespace amber::toolkit
