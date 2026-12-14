/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    container.hpp
 * Purpose: Reads and writes the container used by the level files (.scn, and
 *          .grf after unpacking): a directory of keyed data blocks plus a name
 *          table.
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
    // Kind of the block, a single bit in .grf files and always 0x80000000 in
    // .scn files. See EBlockType.
    std::uint32_t uType;
    // Unique within the container. Blocks refer to each other with it.
    std::uint32_t uId;
};

// Block types observed in .grf files.
enum class EBlockType : std::uint32_t
{
    HEADER = 0x0001,
    REGION = 0x0002,
    OBJECT = 0x0004,
    GEOMETRY = 0x0008,
    MAPPING = 0x0010,
    MATERIAL = 0x0020,
    VALUE_TABLE = 0x2000,
};

// "header", "region", "object", "geometry", "mapping", "material" or
// "value table"; nullptr for other values, such as the 0x80000000 of .scn
// files.
const char* BlockTypeName(std::uint32_t uType);

// One record of the name table. A name does not need to have any entry.
struct SContainerName
{
    std::uint32_t uKey;
    // Meaning not known yet.
    std::uint32_t uUnknown8;
    std::string strName;
};

// One block to write. Offset and size of its directory entry follow from the
// position and the size of the data.
struct SContainerBlock
{
    std::uint32_t uKey;
    std::uint32_t uType;
    std::uint32_t uId;
    std::vector<std::uint8_t> vecData;
};

// Builds the unpacked file from blocks and names. The blocks are stored in the
// given order directly behind the directory, followed by the name table. The
// result is what CContainer::Parse reads. Returns nothing and a reason in
// strError if the content does not fit the format.
std::optional<std::vector<std::uint8_t>> BuildContainer(std::span<const SContainerBlock> blocks,
                                                        std::span<const SContainerName> names, std::string& strError);

class CContainer
{
public:
    // Takes over the data. Everything is validated, so that all returned
    // entries lie inside it. Returns nothing and a reason in strError otherwise.
    static std::optional<CContainer> Parse(std::vector<std::uint8_t> vecData, std::string& strError);

    // Copies all entries with their data, in the order of the directory. Passed
    // to BuildContainer with GetNames() this gives the file again.
    std::vector<SContainerBlock> GetBlocks() const;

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

    // Returns the entry with this block ID, or nullptr.
    const SContainerEntry* FindById(std::uint32_t uId) const;

    // Returns nullptr if the key has no name.
    const std::string* FindName(std::uint32_t uKey) const;

private:
    CContainer() = default;

    std::vector<std::uint8_t> m_vecData;
    std::vector<SContainerEntry> m_vecEntries;
    std::vector<SContainerName> m_vecNames;
    // Key to position in m_vecNames.
    std::unordered_map<std::uint32_t, std::size_t> m_nameIndex;
    // Block ID to position in m_vecEntries.
    std::unordered_map<std::uint32_t, std::size_t> m_idIndex;
};

} // namespace amber::formats
