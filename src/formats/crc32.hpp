/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    crc32.hpp
 * Purpose: The common CRC32 (as in zlib), which names textures and sounds.
 * Source:  General knowledge of the method; its use by the game is described in
 *          docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace amber::formats
{

// Continues a checksum: uStart is the result for the data in front, or 0.
std::uint32_t Crc32(std::span<const std::uint8_t> data, std::uint32_t uStart = 0);

// The checksum of the bytes of a text, as it stands.
std::uint32_t Crc32OfText(std::string_view strText);

// The reverse of Crc32: returns the uStart for which Crc32(data, uStart) is
// uResult.
std::uint32_t ReverseCrc32(std::span<const std::uint8_t> data, std::uint32_t uResult);

} // namespace amber::formats
