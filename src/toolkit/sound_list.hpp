/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_list.hpp
 * Purpose: An audio archive read for the tools, and the sounds of one or more
 *          archives as rows of a table that can be searched and sorted.
 * Source:  Format derived from our own analysis, see docs/formats/audio.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/audio.hpp"
#include "formats/progress.hpp"
#include "toolkit/sound_names.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace amber::toolkit
{

// An archive without the samples, which ReadSamples gets from the file.
struct SAudioFile
{
    std::filesystem::path path;
    std::uint64_t uFileSize = 0;
    formats::SAudioArchive archive;
    // One per entry of the directory; nothing for a block that cannot be read,
    // with the reason at the same position in vecSoundErrors.
    std::vector<std::optional<formats::SSoundBlock>> vecSounds;
    std::vector<std::string> vecSoundErrors;
    // Empty if the archive has no table or it cannot be read; then
    // strMaterialError says why.
    std::vector<formats::SSoundMaterialRecord> vecMaterials;
    std::string strMaterialError;
};

// Reads the archive and the header of every sound block of it. Damaged blocks and a damaged
// material table are kept as errors; only a damaged directory fails. Returns
// nothing and a reason in strError then. pProgress, if given, gets a part for the
// sound blocks, and the reason is formats::CANCELED if it is canceled.
std::optional<SAudioFile> ReadAudioFile(const std::filesystem::path& path, std::string& strError,
                                        formats::CProgress* pProgress = nullptr);

// Reads and unpacks the samples of the sound at a position of the directory, see
// formats::DecodeSamples. Returns nothing and a reason in strError if the file
// is gone or has changed, or for damaged data.
std::optional<std::vector<std::int16_t>> ReadSamples(const SAudioFile& audio, std::size_t uIndex,
                                                     std::string& strError);

// The name of the archive for the tools, for example "Effects": the file name
// without its ending, in UTF-8.
std::string GetArchiveName(const SAudioFile& audio);

// Where a sound stands: the position of its archive among several, and its
// position in the directory there.
struct SSoundPlace
{
    std::size_t uArchive = 0;
    std::size_t uIndex = 0;

    auto operator<=>(const SSoundPlace&) const = default;
};

// The IDs of the sounds and of the sound materials of the tables.
std::unordered_set<std::uint32_t> CollectSoundIds(std::span<const SAudioFile> archives);
std::unordered_set<std::uint32_t> CollectMaterialIds(std::span<const SAudioFile> archives);

struct SSoundRow
{
    SSoundPlace place;
    std::uint32_t uId = 0;
    // See GetArchiveName.
    std::string strArchive;
    // Empty if the levels name no such sound.
    std::string strName;
    // The rest is 0 if the block cannot be read.
    bool bReadable = false;
    double dSeconds = 0.0;
    std::uint32_t uSampleRate = 0;
    std::uint32_t uChannels = 0;
    std::uint32_t uBitsPerSample = 0;
    bool bCompressed = false;
    std::size_t uLines = 0;
    std::size_t uUses = 0;
    // The subtitle lines in UTF-8, one after the other, for the search.
    std::string strSubtitles;
};

enum class ESoundColumn
{
    INDEX,
    ID,
    NAME,
    LENGTH,
    FORMAT,
    LINES,
    USES,
    ARCHIVE,
};

// One row per entry, in the order of the archives and their directories.
// pNames, if given, gives names and uses.
std::vector<SSoundRow> BuildSoundRows(std::span<const SAudioFile> archives, const SSoundNames* pNames);

// "22050 Hz mono 16 bit", with "ADPCM" for compressed sounds.
std::string DescribeSoundFormat(const formats::SSoundBlock& sound);

// True if strText is part of the name, the ID as eight hex digits or the
// subtitles; case does not matter. An empty text matches every row.
bool MatchesSoundFilter(const SSoundRow& row, std::string_view strText);

// Positions in rows of the rows that match, in the order of rows; with archive
// only those of the archive at this position.
std::vector<std::size_t> FilterSoundRows(const std::vector<SSoundRow>& rows, std::string_view strText,
                                         std::optional<std::size_t> archive = std::nullopt);

// Sorts by the column; rows that are equal there keep the order of the
// archives and their directories. Sounds without a name come after the named ones when ascending.
// Formats are compared by sample rate, channels, bits and compression.
void SortSoundRows(std::vector<SSoundRow>& rows, ESoundColumn eColumn, bool bAscending);

} // namespace amber::toolkit
