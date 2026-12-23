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

#include "formats/progress.hpp"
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
    // Empty without relief. Else four bytes per texel in the same order: the
    // surface normal with x along the columns, y along the rows and z out of the
    // surface, each from -1 to 1 stored as 1 to 255 with 0 at 128. The fourth
    // byte is 255.
    std::vector<std::uint8_t> vecNormals;
    // One color for the whole image, as 0xRRGGBB: that of the record, or with a
    // relief the average of the texels shown, as the record often has another
    // color then.
    std::uint32_t uColor = 0;
    // True if some texels are transparent, fully or in part.
    bool bTransparent = false;
    // True if the alpha values are opacities in steps, to be mixed with what lies
    // behind. Else a texel is shown completely or not at all.
    bool bBlended = false;
};

// Returns the unpacked pixel data of a .spz file, or nothing and a reason,
// which is CANCELED if pProgress was canceled. pProgress, if given, learns the
// size and the bytes unpacked so far as its current part.
std::optional<std::vector<std::uint8_t>> UnpackTextureData(std::span<const std::uint8_t> data, std::string& strError,
                                                           CProgress* pProgress = nullptr);

// Color of one record, and for 16 bit textures with a palette their relief. If
// the first palette color is pure blue, texels using it become transparent (our
// interpretation). 16 bit textures without palette deliver color and opacity
// and are blended. Returns nothing and a reason for records that do not fit the
// palettes or the pixel data.
std::optional<SImage> DecodeTexture(const STextureDirectory& directory, const STextureRecord& record,
                                    std::span<const std::uint8_t> pixels, std::string& strError);

// Computes the value the checksums of a level start with. vecNames are names of
// first textures in material slots without a third texture, vecTextureIds the
// IDs of the texture directory. Each pair of them points back to one start
// value; the one that is found most often is the result. Returns nothing if no
// value stands out.
std::optional<std::uint32_t> RecoverTextureStartValue(const std::vector<std::string>& vecNames,
                                                      std::span<const std::uint32_t> vecTextureIds);

// ID of the texture of a material slot. The names are the complete names of the
// first and third texture, the third one empty without a bump map. flSuffix is
// the property "Diffuse", or 1.0.
std::uint32_t ComputeTextureId(std::string_view strFirstName, std::string_view strThirdName, float flSuffix,
                               std::uint32_t uStartValue);

} // namespace amber::formats
