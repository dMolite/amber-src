/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    material.hpp
 * Purpose: Reads material blocks of the level container. A material lists the
 *          textures a model uses.
 * Source:  Format derived from our own analysis, see docs/formats/material.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

// Each slot names up to this many textures.
constexpr std::size_t TEXTURES_PER_SLOT = 3;
constexpr std::size_t COLOUR_CHANNELS = 3;

struct SMaterialSlot
{
    // Keys into the name table of the container. The name is the texture file
    // name, or empty if there is no texture. The three positions are colour,
    // opacity and bump map. The opacity has no texture of its own, it is part of
    // the colour texture.
    std::array<std::uint32_t, TEXTURES_PER_SLOT> uTextureKeys;
    // Colour of the slot as red, green and blue, 0 to 255 each. Slots with
    // textures are almost always neutral (128, 128, 128).
    std::array<std::uint32_t, COLOUR_CHANNELS> uColour;
};

struct SMaterial
{
    std::vector<SMaterialSlot> vecSlots;
};

// Returns nothing and a reason in strError for damaged data.
std::optional<SMaterial> ParseMaterial(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
