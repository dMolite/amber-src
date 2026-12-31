/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    program_text.cpp
 * Purpose: The string tables of a Windows program, see program_text.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/program_text.hpp"

#include "formats/binary_read.hpp"
#include "formats/text.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace amber::formats
{

namespace
{

constexpr std::uint32_t RESOURCE_STRINGS = 6;
constexpr std::uint32_t STRINGS_PER_BLOCK = 16;
constexpr std::uint32_t SIGNATURE = 0x00004550; // "PE", two zeros
constexpr std::uint32_t MAGIC_64_BIT = 0x20B;
// In an entry of a directory: it leads to another directory.
constexpr std::uint32_t DIRECTORY_BIT = 0x80000000U;

// All reads are 0 beyond the end, so that broken files lead nowhere.
class CProgram
{
public:
    explicit CProgram(std::span<const std::uint8_t> data) : m_data(data)
    {
    }

    std::uint32_t Read16(std::uint64_t uOffset) const
    {
        return uOffset + 2 <= m_data.size() ? ReadU16(m_data, static_cast<std::size_t>(uOffset)) : 0;
    }

    std::uint32_t Read32(std::uint64_t uOffset) const
    {
        return uOffset + 4 <= m_data.size() ? ReadU32(m_data, static_cast<std::size_t>(uOffset)) : 0;
    }

    // Finds the sections and the root of the resources.
    bool Open()
    {
        const std::uint64_t uHeader = Read32(0x3C);
        if (Read32(uHeader) != SIGNATURE)
        {
            return false;
        }
        const std::uint64_t uOptional = uHeader + 24;
        const std::uint64_t uSections = uOptional + Read16(uHeader + 20);
        const std::uint32_t uCount = Read16(uHeader + 6);
        for (std::uint32_t i = 0; i < uCount; ++i)
        {
            const std::uint64_t uSection = uSections + (std::uint64_t{i} * 40);
            m_vecSections.push_back({.uAddress = Read32(uSection + 12),
                                     .uSize = std::max(Read32(uSection + 8), Read32(uSection + 16)),
                                     .uOffset = Read32(uSection + 20)});
        }
        // The third of the data directories, whose place depends on the size of
        // the addresses.
        const std::uint64_t uDirectories = uOptional + (Read16(uOptional) == MAGIC_64_BIT ? 112 : 96);
        const std::optional<std::uint64_t> resources = FindOffset(Read32(uDirectories + 16));
        m_uResources = resources.value_or(0);
        return resources.has_value();
    }

    // The place in the file of an address in memory.
    std::optional<std::uint64_t> FindOffset(std::uint32_t uAddress) const
    {
        for (const SSection& section : m_vecSections)
        {
            if (uAddress >= section.uAddress && uAddress - section.uAddress < section.uSize)
            {
                return std::uint64_t{section.uOffset} + (uAddress - section.uAddress);
            }
        }
        return std::nullopt;
    }

    // What the entry with this number leads to, or the first entry; counted from
    // the start of the resources, with DIRECTORY_BIT.
    std::optional<std::uint32_t> FindEntry(std::uint32_t uDirectory, std::optional<std::uint32_t> number) const
    {
        const std::uint64_t uStart = m_uResources + (uDirectory & ~DIRECTORY_BIT);
        const std::uint32_t uCount = Read16(uStart + 12) + Read16(uStart + 14);
        for (std::uint32_t i = 0; i < uCount; ++i)
        {
            const std::uint64_t uEntry = uStart + 16 + (std::uint64_t{i} * 8);
            if (!number || Read32(uEntry) == *number)
            {
                return Read32(uEntry + 4);
            }
        }
        return std::nullopt;
    }

    // The place in the file of the data that uEntry describes.
    std::optional<std::uint64_t> FindData(std::uint32_t uEntry) const
    {
        return FindOffset(Read32(m_uResources + uEntry));
    }

private:
    struct SSection
    {
        std::uint32_t uAddress = 0;
        std::uint32_t uSize = 0;
        std::uint32_t uOffset = 0;
    };

    std::span<const std::uint8_t> m_data;
    std::vector<SSection> m_vecSections;
    std::uint64_t m_uResources = 0;
};

} // namespace

std::optional<std::string> ReadProgramText(std::span<const std::uint8_t> data, std::uint32_t uNumber)
{
    CProgram program(data);
    if (!program.Open())
    {
        return std::nullopt;
    }
    // Kind, block of 16 texts, language.
    std::optional<std::uint32_t> entry = program.FindEntry(DIRECTORY_BIT, RESOURCE_STRINGS);
    for (const std::optional<std::uint32_t> next :
         {std::optional((uNumber / STRINGS_PER_BLOCK) + 1), std::optional<std::uint32_t>()})
    {
        if (!entry || (*entry & DIRECTORY_BIT) == 0)
        {
            return std::nullopt;
        }
        entry = program.FindEntry(*entry, next);
    }
    if (!entry || (*entry & DIRECTORY_BIT) != 0)
    {
        return std::nullopt;
    }
    const std::optional<std::uint64_t> block = program.FindData(*entry);
    if (!block)
    {
        return std::nullopt;
    }
    // Each text begins with its length in units of UTF-16.
    std::uint64_t uOffset = *block;
    for (std::uint32_t i = 0; i < uNumber % STRINGS_PER_BLOCK; ++i)
    {
        uOffset += 2 + (std::uint64_t{program.Read16(uOffset)} * 2);
    }
    const std::uint32_t uLength = program.Read16(uOffset);
    if (uLength == 0 || uOffset + 2 + (std::uint64_t{uLength} * 2) > data.size())
    {
        return std::nullopt;
    }
    std::u16string strText;
    for (std::uint32_t i = 0; i < uLength; ++i)
    {
        strText += static_cast<char16_t>(program.Read16(uOffset + 2 + (std::uint64_t{i} * 2)));
    }
    return Utf16ToUtf8(strText);
}

} // namespace amber::formats
