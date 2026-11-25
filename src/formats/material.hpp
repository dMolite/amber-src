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

struct SMaterialSlot
{
    // Keys into the name table of the container. The name is the texture file
    // name, or empty if there is no texture. What the three positions stand for
    // is not confirmed yet.
    std::array<std::uint32_t, TEXTURES_PER_SLOT> uTextureKeys;
};

struct SMaterial
{
    std::vector<SMaterialSlot> vecSlots;
    // TEXTURES_PER_SLOT values per slot. Meaning and order not known yet.
    std::vector<std::uint32_t> vecUnknownValues;
};

// Returns nothing and a reason in strError for damaged data.
std::optional<SMaterial> ParseMaterial(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
