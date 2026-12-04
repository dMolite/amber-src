/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    byte_builder.hpp
 * Purpose: Helpers to build synthetic binary test data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace amber::tests
{

inline void AppendU32(std::vector<std::uint8_t>& vecData, std::uint32_t uValue)
{
    for (unsigned uShift = 0; uShift < 32; uShift += 8)
    {
        vecData.push_back(static_cast<std::uint8_t>(uValue >> uShift));
    }
}

inline void AppendF32(std::vector<std::uint8_t>& vecData, float flValue)
{
    AppendU32(vecData, std::bit_cast<std::uint32_t>(flValue));
}

inline void AppendFloats(std::vector<std::uint8_t>& vecData, std::initializer_list<float> flValues)
{
    for (const float flValue : flValues)
    {
        AppendF32(vecData, flValue);
    }
}

inline void SetU32(std::vector<std::uint8_t>& vecData, std::size_t uOffset, std::uint32_t uValue)
{
    for (std::size_t i = 0; i < 4; ++i)
    {
        vecData[uOffset + i] = static_cast<std::uint8_t>(uValue >> (8U * i));
    }
}

inline void AppendText(std::vector<std::uint8_t>& vecData, std::string_view strText)
{
    vecData.insert(vecData.end(), strText.begin(), strText.end());
}

} // namespace amber::tests
