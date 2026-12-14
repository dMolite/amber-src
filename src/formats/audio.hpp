/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio.hpp
 * Purpose: Audio archives (.tpa): the directory of the sounds, the header
 *          and subtitles of each sound block, the decoding of its samples,
 *          and the sound material table.
 * Source:  Format derived from our own analysis, see docs/formats/audio.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace amber::formats
{

// One entry of the directory. Several entries may name the same block.
struct SAudioEntry
{
    // Often the CRC32 of the name of the sound in lower case.
    std::uint32_t uSoundId;
    // Position and length of the sound block in the archive.
    std::uint32_t uOffset;
    std::uint32_t uLength;
    // 0 to 2, set for voices of creatures; its meaning is not known.
    float flFirstValue;
    // 0 or down to -30; perhaps a change of the volume in decibels.
    float flSecondValue;
};

struct SAudioArchive
{
    // In the order of the file, which is not sorted by ID.
    std::vector<SAudioEntry> vecEntries;
    // Number of different sound blocks.
    std::uint32_t uBlockCount;
    // Where the sound blocks end and the sound material table starts.
    std::uint32_t uDataEnd;
    // Records of the sound material table, 0 if the archive has none.
    std::uint32_t uMaterialRecordCount;
};

// One line of the subtitles of a sound.
struct SSubtitleLine
{
    // Time from the start of this line to the start of the next one, in units
    // of about 0.21 s (interpretation).
    std::uint32_t uDuration;
    // As stored, in the 8 bit code page of the game.
    std::string strText;
};

struct SSoundBlock
{
    std::uint32_t uSampleRate;
    // 16, or 8 for some sounds without compression.
    std::uint32_t uBitsPerSample;
    // 1 or 2.
    std::uint32_t uChannels;
    // IMA ADPCM with 4 bits per sample; the unpacked samples have 16 bits.
    bool bCompressed;
    // Position and size of the stored sound data in the archive.
    std::uint32_t uDataOffset;
    std::uint32_t uDataSize;
    // Size of the samples after unpacking, in bytes.
    std::uint32_t uUnpackedSize;
    // Empty if the sound has no subtitles.
    std::vector<SSubtitleLine> vecLines;
};

// One of the three sounds of a sound material record.
struct SSoundSlot
{
    bool bUsed;
    // A sound of the same archive; 0 if the slot is not used.
    std::uint32_t uSoundId;
    // Meaning not known; meaningless if the slot is not used.
    std::array<float, 10> flValues;
};

// A record of the sound material table: the sounds of a pair of materials,
// perhaps those heard when things of the two touch (interpretation).
struct SSoundMaterialRecord
{
    // CRC32 of the lower-case names of the materials; the first is not larger.
    std::uint32_t uFirstMaterial;
    std::uint32_t uSecondMaterial;
    // Bits 0 to 6: 1 or 2 slots of 0 and 1 used; bit 7: slot 2 used.
    std::uint32_t uFlags;
    // 0 to 59, mostly 0.35; meaning not known.
    float flValue;
    std::array<SSoundSlot, 3> slots;
};

// The sound ID of a name: CRC32 of the name in lower case. Sound materials
// are numbered the same way.
std::uint32_t SoundNameId(std::string_view strName);

// Checks that the directory and the sound blocks lie within the file; the blocks
// themselves are read by ParseSoundBlock. Returns nothing and a reason in
// strError for damaged data.
std::optional<SAudioArchive> ParseAudioArchive(std::span<const std::uint8_t> data, std::string& strError);

// Reads the block of an entry of the archive in data. Returns nothing and a
// reason in strError for damaged data.
std::optional<SSoundBlock> ParseSoundBlock(std::span<const std::uint8_t> data, const SAudioEntry& entry,
                                           std::string& strError);

// Reads the sound material table behind the sound blocks; empty if the archive
// has none. Returns nothing and a reason in strError for damaged records.
std::optional<std::vector<SSoundMaterialRecord>>
ParseSoundMaterials(std::span<const std::uint8_t> data, const SAudioArchive& archive, std::string& strError);

// Samples per channel after unpacking.
std::uint32_t GetFrameCount(const SSoundBlock& sound);

// Length of the sound in seconds.
double GetSeconds(const SSoundBlock& sound);

// Seconds of one unit of SSubtitleLine::uDuration. Measured between 0.21 and
// 0.22 s; interpretation, see docs/formats/audio.md.
inline constexpr double SUBTITLE_SECONDS_PER_UNIT = 0.21;

// The subtitle line shown dSeconds after the start of the sound: the last one
// that starts before. The last line stays to the end. Nothing for a sound
// without subtitles.
std::optional<std::size_t> FindSubtitleLine(const SSoundBlock& sound, double dSeconds);

// Unpacks the samples of the sound from the archive in data into 16 bit
// samples, GetFrameCount per channel, the channels interleaved. 8 bit samples
// are widened. The archive does not store the last 1 to 8 samples of
// compressed sounds; they repeat the last stored one. Returns nothing and a
// reason in strError for damaged data.
std::optional<std::vector<std::int16_t>> DecodeSamples(std::span<const std::uint8_t> data, const SSoundBlock& sound,
                                                       std::string& strError);

} // namespace amber::formats
