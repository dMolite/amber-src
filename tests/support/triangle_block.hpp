/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    triangle_block.hpp
 * Purpose: The bytes of a small triangle model block, for the tests of the
 *          parser and of everything that reads it from a container.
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

// Offset of the indices in MakeTriangleBlock.
constexpr std::size_t TRIANGLE_BLOCK_INDICES = 40 + 3 * 12;

// One triangle: 3 points, 3 indices and 1 extra point. The second corner has no
// normal of its own.
inline std::vector<std::uint8_t> MakeTriangleBlock()
{
    std::vector<std::uint8_t> vecData;
    // three unknown words, then P, F, I, E and three unknown words
    for (const std::uint32_t uValue : {1U, 2U, 3U, 3U, 1U, 3U, 1U, 128U, 128U, 129U})
    {
        AppendU32(vecData, uValue);
    }
    AppendFloats(vecData, {0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F});
    for (const std::uint32_t uIndex : {0U, 1U, 2U})
    {
        AppendU32(vecData, uIndex);
    }
    // face normal, three corner normals, extra point
    AppendFloats(vecData, {0.0F, 0.0F, 1.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 7.0F, 8.0F, 9.0F});
    return vecData;
}

} // namespace amber::tests
