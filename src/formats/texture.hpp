/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture.hpp
 * Purpose: Unpacks the pixel data of a level (.spz), turns single textures into
 *          RGBA images and finds the ID that belongs to texture names.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/texture_directory.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace amber::formats
{

struct SImage
{
    std::uint32_t uWidth = 0;
    std::uint32_t uHeight = 0;
    // Four bytes per texel (red, green, blue, alpha), the rows in the order of
    // the file.
    std::vector<std::uint8_t> vecRgba;
    // True if some texels are transparent.
    bool bTransparent = false;
};

// Returns the unpacked pixel data of a .spz file, or nothing and a reason.
std::optional<std::vector<std::uint8_t>> UnpackTextureData(std::span<const std::uint8_t> data, std::string& strError);

// Colour of one record. The relief information of 16 bit textures is ignored.
// If the first palette colour is pure blue, texels using it become transparent
// (our interpretation). Returns nothing and a reason for records that do not fit
// the palettes or the pixel data.
std::optional<SImage> DecodeTexture(const STextureDirectory& directory, const STextureRecord& record,
                                    std::span<const std::uint8_t> pixels, std::string& strError);

// The value the checksums of a level start with, by the file name without
// ending, ignoring case. Known for the levels of the original game only.
std::optional<std::uint32_t> FindTextureStartValue(std::string_view strLevel);

// ID of the texture of a material slot. The names are the complete names of the
// first and third texture, the third one empty without a bump map. flSuffix is
// the property "Diffuse", or 1.0.
std::uint32_t ComputeTextureId(std::string_view strFirstName, std::string_view strThirdName, float flSuffix,
                               std::uint32_t uStartValue);

} // namespace amber::formats
