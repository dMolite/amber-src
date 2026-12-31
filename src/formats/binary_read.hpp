/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    binary_read.hpp
 * Purpose: Small helpers to read values from binary file data independently of
 *          the byte order of the host.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>

namespace amber::formats
{

// The caller has to make sure that uOffset + 2 does not exceed the data.
inline std::uint32_t ReadU16(std::span<const std::uint8_t> data, std::size_t uOffset)
{
    return static_cast<std::uint32_t>(data[uOffset]) | static_cast<std::uint32_t>(data[uOffset + 1]) << 8U;
}

// The caller has to make sure that uOffset + 4 does not exceed the data.
inline std::uint32_t ReadU32(std::span<const std::uint8_t> data, std::size_t uOffset)
{
    return static_cast<std::uint32_t>(data[uOffset]) | static_cast<std::uint32_t>(data[uOffset + 1]) << 8U |
           static_cast<std::uint32_t>(data[uOffset + 2]) << 16U | static_cast<std::uint32_t>(data[uOffset + 3]) << 24U;
}

// 32 bit IEEE float, same preconditions as ReadU32.
inline float ReadF32(std::span<const std::uint8_t> data, std::size_t uOffset)
{
    return std::bit_cast<float>(ReadU32(data, uOffset));
}

} // namespace amber::formats
