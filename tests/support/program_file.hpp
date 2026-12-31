/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    program_file.hpp
 * Purpose: Builds a small Windows program that only holds texts, for tests.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace amber::tests
{

// With one section, whose address in memory differs from its place in the file,
// and the text with the number uNumber.
inline std::vector<std::uint8_t> MakeProgram(std::uint32_t uNumber, std::u16string_view strText, bool b64Bit = false)
{
    constexpr std::size_t HEADER = 0x40;
    constexpr std::size_t OPTIONAL_HEADER = HEADER + 24;
    constexpr std::size_t OPTIONAL_SIZE = 240;
    constexpr std::size_t SECTION = OPTIONAL_HEADER + OPTIONAL_SIZE;
    constexpr std::uint32_t FILE_START = 0x200;
    constexpr std::uint32_t ADDRESS = 0x5000;
    constexpr std::uint32_t TEXTS = 0x100;
    constexpr std::uint32_t SUBDIRECTORY = 0x80000000U;
    constexpr std::uint32_t SIZE = 0x400;

    std::vector<std::uint8_t> vecData(FILE_START + SIZE);
    const auto set16 = [&vecData](std::size_t uOffset, std::uint32_t uValue)
    {
        vecData[uOffset] = static_cast<std::uint8_t>(uValue);
        vecData[uOffset + 1] = static_cast<std::uint8_t>(uValue >> 8U);
    };
    const auto set32 = [&set16](std::size_t uOffset, std::uint32_t uValue)
    {
        set16(uOffset, uValue & 0xFFFFU);
        set16(uOffset + 2, uValue >> 16U);
    };
    set32(0x3C, HEADER);
    set32(HEADER, 0x4550);
    set16(HEADER + 6, 1);
    set16(HEADER + 20, OPTIONAL_SIZE);
    set16(OPTIONAL_HEADER, b64Bit ? 0x20B : 0x10B);
    set32(OPTIONAL_HEADER + (b64Bit ? 112 : 96) + 16, ADDRESS);
    set32(SECTION + 8, SIZE);
    set32(SECTION + 12, ADDRESS);
    set32(SECTION + 16, SIZE);
    set32(SECTION + 20, FILE_START);

    // One entry on each level: the kind, the block and the language.
    const auto setDirectory = [&](std::uint32_t uOffset, std::uint32_t uId, std::uint32_t uTarget)
    {
        set16(FILE_START + uOffset + 14, 1);
        set32(FILE_START + uOffset + 16, uId);
        set32(FILE_START + uOffset + 20, uTarget);
    };
    setDirectory(0, 6, SUBDIRECTORY | 0x20U);
    setDirectory(0x20, (uNumber / 16) + 1, SUBDIRECTORY | 0x40U);
    setDirectory(0x40, 1033, 0x60);
    set32(FILE_START + 0x60, ADDRESS + TEXTS);
    set32(FILE_START + 0x64, SIZE - TEXTS);

    // The other texts of the block are empty.
    std::size_t uText = FILE_START + TEXTS + (std::size_t{uNumber % 16} * 2);
    set16(uText, static_cast<std::uint32_t>(strText.size()));
    for (const char16_t cCharacter : strText)
    {
        uText += 2;
        set16(uText, cCharacter);
    }
    return vecData;
}

} // namespace amber::tests
