/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    binary_write.hpp
 * Purpose: Small helpers to write values into binary file data independently
 *          of the byte order of the host. Counterpart of binary_read.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace amber::formats
{

// Appends the value as 32 bit little-endian.
inline void AppendU32(std::vector<std::uint8_t>& vecData, std::uint32_t uValue)
{
    for (unsigned uShift = 0; uShift < 32; uShift += 8)
    {
        vecData.push_back(static_cast<std::uint8_t>(uValue >> uShift));
    }
}

} // namespace amber::formats
