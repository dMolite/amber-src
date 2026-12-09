/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_names.hpp
 * Purpose: Names of sounds and sound materials, and where the levels use the
 *          sounds, found by the CRC32 of the text values of the value tables.
 * Source:  Our own analysis, see docs/formats/audio.md and valuetable.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/value_table.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace amber::toolkit
{

// A property of a level that names a sound.
struct SNameUse
{
    // The file name of the level without its ending, for example "jr".
    std::string strLevel;
    // The names from the property set down to the property, joined by dots, for
    // example "VocalRaptorTear.A00". In the game files the property set is
    // named like one of its placements.
    std::string strProperty;
};

struct SNamedId
{
    // In lower case, as the ID is built from it.
    std::string strName;
    // In the order of the levels and their values, each place once.
    std::vector<SNameUse> vecUses;
};

struct SSoundNames
{
    std::unordered_map<std::uint32_t, SNamedId> sounds;
    // Only the names: nearly every object has a sound material.
    std::unordered_map<std::uint32_t, std::string> materials;
};

// Adds the text values of the table whose ID (formats::SoundNameId) is one of
// soundIds or materialIds. A value of a property "SoundMaterial" names a sound
// material; if its text is also the name of a sound, it names that sound
// without using it. Levels are expected one after the other.
void AddSoundNames(const formats::SValueTable& table, std::string_view strLevel,
                   const std::unordered_set<std::uint32_t>& soundIds,
                   const std::unordered_set<std::uint32_t>& materialIds, SSoundNames& names);

// Reads the value tables of all levels (.grf) in the folder, in the order of
// their names. Levels that cannot be read are reported in vecWarnings.
SSoundNames CollectSoundNames(const std::filesystem::path& folder, const std::unordered_set<std::uint32_t>& soundIds,
                              const std::unordered_set<std::uint32_t>& materialIds,
                              std::vector<std::string>& vecWarnings);

} // namespace amber::toolkit
