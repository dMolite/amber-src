/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_cache.hpp
 * Purpose: The sound cache of a user (soundcache.ae): the names of sounds that
 *          levels opened before gave, so that they are at hand at once.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/sound_names.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace amber::toolkit
{

// The names one level gave, for the audio archives it was opened with.
struct SCachedLevel
{
    // UTF-8 path of the level, which tells the levels of the cache apart.
    std::string strPath;
    // The name in the uses: the file name without its ending.
    std::string strName;
    // Size and time of the last change; when they differ from the file, the
    // level has changed and its names are dropped.
    std::uintmax_t uSize = 0;
    std::int64_t iModified = 0;
    // The uses name the level by strName.
    SSoundNames names;
};

struct SSoundCache
{
    std::vector<SCachedLevel> vecLevels;
};

// The level at path with its size and time, without names. Nothing if the file
// cannot be found.
std::optional<SCachedLevel> StampLevel(const std::filesystem::path& path);

// An empty cache if the file does not exist yet. Returns nothing and a reason
// in strError if it cannot be read or is damaged.
std::optional<SSoundCache> ReadSoundCache(const std::filesystem::path& path, std::string& strError);

// Returns false and a reason in strError if the file cannot be written.
bool WriteSoundCache(const std::filesystem::path& path, const SSoundCache& cache, std::string& strError);

// Adds the names of a level. The names of the same level, same size and time,
// are joined; a changed level replaces the one of the same path.
void AddToSoundCache(SSoundCache& cache, SCachedLevel level);

// Drops the levels whose file has changed or is gone. Returns how many.
std::size_t DropChangedLevels(SSoundCache& cache);

// The names of all levels together, in the order of the cache.
SSoundNames MergeSoundCache(const SSoundCache& cache);

} // namespace amber::toolkit
