/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    container.cpp
 * Purpose: Parsing and validation of the level container.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"

#include "formats/binary_read.hpp"

#include <utility>

namespace amber::formats
{

namespace
{

constexpr std::uint32_t MAGIC = 0x0ACEBABE;
constexpr std::size_t HEADER_SIZE = 48;
constexpr std::size_t ENTRY_SIZE = 32;
// Key, length and one unknown field in front of the characters.
constexpr std::size_t NAME_HEADER_SIZE = 12;

} // namespace

std::optional<CContainer> CContainer::Parse(std::vector<std::uint8_t> vecData, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    const std::span<const std::uint8_t> data(vecData);
    if (data.size() < HEADER_SIZE || ReadU32(data, 0) != MAGIC)
    {
        return Fail("not a level container");
    }
    if (ReadU32(data, 4) != data.size())
    {
        return Fail("stored size differs from the data size");
    }

    const std::size_t uEntryCount = ReadU32(data, 8);
    const std::size_t uNameCount = ReadU32(data, 12);
    const std::size_t uNameTableSize = ReadU32(data, 16);
    const std::size_t uNameTableOffset = ReadU32(data, 20);

    // Compare by division and subtraction, sums of file values could overflow.
    if (uEntryCount > (data.size() - HEADER_SIZE) / ENTRY_SIZE)
    {
        return Fail("directory is larger than the file");
    }
    const std::size_t uDataStart = HEADER_SIZE + uEntryCount * ENTRY_SIZE;
    if (uNameTableOffset < uDataStart || uNameTableOffset > data.size() ||
        uNameTableSize != data.size() - uNameTableOffset)
    {
        return Fail("name table does not fit the file");
    }

    CContainer container;
    container.m_vecEntries.reserve(uEntryCount);
    for (std::size_t i = 0; i < uEntryCount; ++i)
    {
        const std::size_t uBase = HEADER_SIZE + i * ENTRY_SIZE;
        const SContainerEntry entry = {ReadU32(data, uBase), ReadU32(data, uBase + 8), ReadU32(data, uBase + 12),
                                       ReadU32(data, uBase + 24), ReadU32(data, uBase + 28)};
        if (entry.uOffset < uDataStart || entry.uOffset > uNameTableOffset ||
            entry.uSize > uNameTableOffset - entry.uOffset)
        {
            return Fail("entry points outside the data area");
        }
        container.m_idIndex.emplace(entry.uId, container.m_vecEntries.size());
        container.m_vecEntries.push_back(entry);
    }

    std::size_t uPos = uNameTableOffset;
    for (std::size_t i = 0; i < uNameCount; ++i)
    {
        if (data.size() - uPos < NAME_HEADER_SIZE)
        {
            return Fail("name table ends too early");
        }
        const std::uint32_t uKey = ReadU32(data, uPos);
        // The length includes the terminating zero.
        const std::size_t uLength = ReadU32(data, uPos + 4);
        const std::uint32_t uUnknown = ReadU32(data, uPos + 8);
        uPos += NAME_HEADER_SIZE;
        if (uLength == 0 || uLength > data.size() - uPos || data[uPos + uLength - 1] != 0)
        {
            return Fail("damaged name record");
        }

        const auto* pFirst = reinterpret_cast<const char*>(data.data() + uPos);
        container.m_nameIndex.emplace(uKey, container.m_vecNames.size());
        container.m_vecNames.push_back({uKey, uUnknown, std::string(pFirst, uLength - 1)});
        uPos += uLength;
    }
    if (uPos != data.size())
    {
        return Fail("unexpected data after the name table");
    }

    container.m_vecData = std::move(vecData);
    return container;
}

std::span<const std::uint8_t> CContainer::GetData(const SContainerEntry& entry) const
{
    return std::span<const std::uint8_t>(m_vecData).subspan(entry.uOffset, entry.uSize);
}

const SContainerEntry* CContainer::FindById(std::uint32_t uId) const
{
    const auto it = m_idIndex.find(uId);
    return it != m_idIndex.end() ? &m_vecEntries[it->second] : nullptr;
}

const std::string* CContainer::FindName(std::uint32_t uKey) const
{
    const auto it = m_nameIndex.find(uKey);
    return it != m_nameIndex.end() ? &m_vecNames[it->second].strName : nullptr;
}

} // namespace amber::formats
