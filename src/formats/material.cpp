/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    material.cpp
 * Purpose: Parsing of material blocks.
 * Source:  Format derived from our own analysis, see docs/formats/material.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/material.hpp"

#include "formats/binary_read.hpp"

namespace amber::formats
{

namespace
{

// Also the size of the part in front of the slots and behind them together.
constexpr std::size_t SIZE_PER_SLOT = 24;

} // namespace

std::optional<SMaterial> ParseMaterial(std::span<const std::uint8_t> data, std::string& strError)
{
    // Divide instead of multiplying the count, which could overflow.
    if (data.size() < SIZE_PER_SLOT || data.size() % SIZE_PER_SLOT != 0 ||
        ReadU32(data, 0) != data.size() / SIZE_PER_SLOT - 1)
    {
        strError = "material size does not match the slot count";
        return std::nullopt;
    }
    const std::size_t uSlotCount = ReadU32(data, 0);

    // The block stores all first textures, then all second ones, then all third
    // ones. The colours follow in the same way, one list per channel.
    SMaterial material;
    material.vecSlots.resize(uSlotCount);
    std::size_t uPos = 4;
    for (std::size_t uList = 0; uList < TEXTURES_PER_SLOT; ++uList)
    {
        for (std::size_t i = 0; i < uSlotCount; ++i, uPos += 4)
        {
            material.vecSlots[i].uTextureKeys[uList] = ReadU32(data, uPos);
        }
    }

    for (std::size_t uChannel = 0; uChannel < COLOUR_CHANNELS; ++uChannel)
    {
        for (std::size_t i = 0; i < uSlotCount; ++i, uPos += 4)
        {
            material.vecSlots[i].uColour[uChannel] = ReadU32(data, uPos);
        }
    }

    return material;
}

} // namespace amber::formats
