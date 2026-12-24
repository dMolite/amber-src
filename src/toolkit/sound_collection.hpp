/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_collection.hpp
 * Purpose: Several audio archives together, and the search for a sound in all
 *          of them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/sound_list.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace amber::toolkit
{

// The archives in the order they were added. The same ID may stand in several
// of them, with the same sound or another one; which one the game takes is not
// known, so the search returns every place.
class CSoundCollection
{
public:
    // Adds the archive at the end; one of the same path is replaced instead and
    // keeps its position. Returns the position.
    std::size_t Add(SAudioFile archive);
    void Clear();

    // Position of the archive read from path; nothing if there is none.
    std::optional<std::size_t> FindArchive(const std::filesystem::path& path) const;

    const std::vector<SAudioFile>& GetArchives() const
    {
        return m_vecArchives;
    }

    bool IsEmpty() const
    {
        return m_vecArchives.empty();
    }

    // The entries of all directories, an ID in two archives counted twice.
    std::size_t GetSoundCount() const;

    // True if there is an entry at the place. The functions below need one.
    bool Contains(const SSoundPlace& place) const;
    const SAudioFile& GetArchive(const SSoundPlace& place) const;
    std::uint32_t GetId(const SSoundPlace& place) const;
    // Nothing for a block that cannot be read.
    const std::optional<formats::SSoundBlock>& GetSound(const SSoundPlace& place) const;

    // Every place of the ID, in the order of the archives and their
    // directories; empty if no archive has it. Valid until the archives change.
    std::span<const SSoundPlace> Find(std::uint32_t uSoundId) const;

private:
    void BuildIndex();

    std::vector<SAudioFile> m_vecArchives;
    std::unordered_map<std::uint32_t, std::vector<SSoundPlace>> m_places;
};

} // namespace amber::toolkit
