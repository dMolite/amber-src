/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    png_write.hpp
 * Purpose: Writes images as PNG files, so that textures can be opened with any
 *          program. The pixels are stored without compression.
 * Source:  General knowledge of the PNG format (RFC 2083) and of zlib streams
 *          (RFC 1950, RFC 1951)
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace amber::formats
{

// Builds a PNG file of 8 bit RGBA from four bytes per pixel (red, green, blue,
// alpha), row by row from the top. Returns nothing if the size is zero, does not
// match the number of bytes or the file would not fit 32 bit sizes.
std::optional<std::vector<std::uint8_t>> BuildPng(std::uint32_t uWidth, std::uint32_t uHeight,
                                                  std::span<const std::uint8_t> rgba);

} // namespace amber::formats
