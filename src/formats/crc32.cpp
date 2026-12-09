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

// The highest byte of the table entries is different for every entry, so it
// tells which entry a step has used.
constexpr std::array<std::uint8_t, 256> MakeReverseTable()
{
    std::array<std::uint8_t, 256> table{};
    for (std::size_t i = 0; i < TABLE.size(); ++i)
    {
        table[TABLE[i] >> 24U] = static_cast<std::uint8_t>(i);
    }
    return table;
}

constexpr std::array<std::uint8_t, 256> ENTRY_BY_HIGH_BYTE = MakeReverseTable();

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

std::uint32_t Crc32OfText(std::string_view strText)
{
    return Crc32({reinterpret_cast<const std::uint8_t*>(strText.data()), strText.size()});
}

std::uint32_t ReverseCrc32(std::span<const std::uint8_t> data, std::uint32_t uResult)
{
    std::uint32_t uValue = ~uResult;
    for (auto it = data.rbegin(); it != data.rend(); ++it)
    {
        const std::uint8_t uEntry = ENTRY_BY_HIGH_BYTE[uValue >> 24U];
        uValue = (uValue ^ TABLE[uEntry]) << 8U | static_cast<std::uint32_t>(uEntry ^ *it);
    }
    return ~uValue;
}

} // namespace amber::formats
