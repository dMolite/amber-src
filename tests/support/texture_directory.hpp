/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_directory.hpp
 * Purpose: A small synthetic texture directory (.pid) for tests.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "support/byte_builder.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace amber::tests
{

// Where the palette and the record of MakeTextureDirectory start.
inline constexpr std::size_t DIRECTORY_PALETTE = 32;
inline constexpr std::size_t DIRECTORY_RECORD = DIRECTORY_PALETTE + 16 + (3 * 4);

// One palette with three colors and one record of a 2 x 2 texture with 8 bit
// texels at the start of the pixel data.
inline std::vector<std::uint8_t> MakeTextureDirectory()
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue :
         {0x130U, 16U, std::uint32_t{DIRECTORY_RECORD}, 1U, std::uint32_t{DIRECTORY_PALETTE}, 1U, 0x600000U, 8U})
    {
        AppendU32(vecData, uValue);
    }
    // size, number of colors, ID, colors, one unknown value
    for (const std::uint32_t uValue : {28U, 3U, 0xABU, 0x0000FFU, 0x112233U, 0x445566U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    for (const std::uint32_t uValue : {56U, 0U, 2U, 2U, 2U, 8U, 0x808080U, 0U, 0U, 0U, 0U, 0U, 77U, 0U})
    {
        AppendU32(vecData, uValue);
    }
    return vecData;
}

} // namespace amber::tests
