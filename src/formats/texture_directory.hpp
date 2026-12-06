/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_directory.hpp
 * Purpose: Reads the texture directory of a level (.pid): the palettes and where
 *          each texture lies in the pixel data.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

struct SPalette
{
    std::uint32_t uId;
    // 0x00RRGGBB
    std::vector<std::uint32_t> vecColours;
};

// The palette number of a record without palette.
constexpr std::uint32_t NO_PALETTE = 0xFFFFFFFF;

struct STextureRecord
{
    // Position of the first texel in the unpacked pixel data.
    std::uint32_t uPixelOffset;
    std::uint32_t uWidth;
    std::uint32_t uHeight;
    // Distance between two rows in bytes.
    std::uint32_t uRowPitch;
    // 8 or 16 in the original files.
    std::uint32_t uBitsPerTexel;
    // For 8 bit textures close to the average colour.
    std::uint32_t uColour;
    // Number of the palette, NO_PALETTE for none.
    std::uint32_t uPalette;
    // Shared by a base image and its mipmaps.
    std::uint32_t uTextureId;
    // 0 for a base image, else the size of the mipmap, coded.
    std::uint32_t uMipSize;
};

struct STextureDirectory
{
    std::vector<SPalette> vecPalettes;
    std::vector<STextureRecord> vecRecords;
};

// The palette numbers and pixel positions of the records are not checked here;
// decoding a texture does that. Returns nothing and a reason in strError for
// damaged data.
std::optional<STextureDirectory> ParseTextureDirectory(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
