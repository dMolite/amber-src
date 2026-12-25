/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_collection.hpp
 * Purpose: Several audio archives together, the search for a sound in all of
 *          them, and which archives belong to a level.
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
#include <string>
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
    // Takes out the archive read from path. The archives after it move up, so
    // places noted before count no more. Returns false if there is none.
    bool Remove(const std::filesystem::path& path);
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

// The archives for a level: those of the user's list of UTF-8 paths, or, if it
// is empty, every audio archive (.tpa) in the folder of the level.
std::vector<std::filesystem::path> FindLevelArchives(const std::filesystem::path& level,
                                                     std::span<const std::string> list);

struct SAudioFilesRead
{
    std::vector<SAudioFile> vecArchives;
    // One line for each archive that cannot be read, with its path.
    std::vector<std::string> vecErrors;
};

// Reads the archives one after the other, each as a step of progress. Returns
// early with those read so far if it is canceled.
SAudioFilesRead ReadAudioFiles(std::span<const std::filesystem::path> paths, formats::CProgress& progress);

// What changes when a level is opened.
struct SArchiveChange
{
    std::vector<std::filesystem::path> vecClose;
    std::vector<std::filesystem::path> vecLoad;
};

// Loads the wanted archives that are not open, each once, and closes those that
// a level before loaded (loaded) and that are not wanted now. An archive the
// user opened stays.
SArchiveChange ChangeArchives(const CSoundCollection& sounds, std::span<const std::filesystem::path> loaded,
                              std::span<const std::filesystem::path> wanted);

} // namespace amber::toolkit
