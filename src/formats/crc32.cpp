/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    crc32.cpp
 * Purpose: Table driven CRC32 with the reflected polynomial 0xEDB88320.
 * Source:  General knowledge of the method, see crc32.hpp
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/crc32.hpp"

#include <array>

namespace amber::formats
{

namespace
{

constexpr std::uint32_t POLYNOMIAL = 0xEDB88320U;

constexpr std::array<std::uint32_t, 256> MakeTable()
{
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t uByte = 0; uByte < table.size(); ++uByte)
    {
        std::uint32_t uValue = uByte;
        for (int iBit = 0; iBit < 8; ++iBit)
        {
            uValue = (uValue >> 1U) ^ ((uValue & 1U) != 0 ? POLYNOMIAL : 0U);
        }
        table[uByte] = uValue;
    }
    return table;
}

constexpr std::array<std::uint32_t, 256> TABLE = MakeTable();

} // namespace

std::uint32_t Crc32(std::span<const std::uint8_t> data, std::uint32_t uStart)
{
    std::uint32_t uValue = ~uStart;
    for (const std::uint8_t uByte : data)
    {
        uValue = TABLE[(uValue ^ uByte) & 0xFFU] ^ (uValue >> 8U);
    }
    return ~uValue;
}

} // namespace amber::formats
