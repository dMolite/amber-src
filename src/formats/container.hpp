/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    container.hpp
 * Purpose: Reads the container used by the level files (.scn, and .grf after
 *          unpacking): a directory of keyed data blocks plus a name table.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace amber::formats
{

// One directory entry. Several entries may share a key.
struct SContainerEntry
{
    std::uint32_t uKey;
    std::uint32_t uOffset;
    std::uint32_t uSize;
    // Fields whose meaning is not known yet, at byte 20, 24 and 28.
    std::uint32_t uUnknown20;
    std::uint32_t uUnknown24;
    std::uint32_t uUnknown28;
};

// One record of the name table. A name does not need to have any entry.
struct SContainerName
{
    std::uint32_t uKey;
    // Meaning not known yet.
    std::uint32_t uUnknown8;
    std::string strName;
};

class CContainer
{
public:
    // Takes over the data. Everything is validated, so that all returned
    // entries lie inside it. Returns nothing and a reason in strError otherwise.
    static std::optional<CContainer> Parse(std::vector<std::uint8_t> vecData, std::string& strError);

    const std::vector<SContainerEntry>& GetEntries() const
    {
        return m_vecEntries;
    }

    const std::vector<SContainerName>& GetNames() const
    {
        return m_vecNames;
    }

    // Data of an entry of this container, valid as long as the container.
    std::span<const std::uint8_t> GetData(const SContainerEntry& entry) const;

    // Returns nullptr if the key has no name.
    const std::string* FindName(std::uint32_t uKey) const;

private:
    CContainer() = default;

    std::vector<std::uint8_t> m_vecData;
    std::vector<SContainerEntry> m_vecEntries;
    std::vector<SContainerName> m_vecNames;
    // Key to position in m_vecNames.
    std::unordered_map<std::uint32_t, std::size_t> m_nameIndex;
};

} // namespace amber::formats
