/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio.cpp
 * Purpose: Parsing and validation of audio archives, their sound blocks and
 *          their sound material table, and decoding of PCM and IMA ADPCM
 *          samples.
 * Source:  Format derived from our own analysis, see docs/formats/audio.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/audio.hpp"

#include "formats/binary_read.hpp"
#include "formats/crc32.hpp"
#include "formats/text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <unordered_set>

namespace amber::formats
{

namespace
{

// First value of every archive, probably the version of the format.
constexpr std::uint32_t ARCHIVE_VERSION = 0x150;
constexpr std::size_t ENTRY_SIZE = 56;
constexpr std::size_t MATERIAL_RECORD_SIZE = 152;
constexpr std::size_t SLOT_COUNT = 3;
constexpr std::size_t SLOT_VALUES = 10;
constexpr std::size_t SLOT_IDS_OFFSET = 20;
constexpr std::size_t SLOT_VALUES_OFFSET = 32;
// The lowest bits count the used slots of 0 and 1, the next one marks slot 2.
constexpr std::uint32_t SLOT_COUNT_MASK = 0x7F;
constexpr std::uint32_t THIRD_SLOT_FLAG = 0x80;

constexpr std::uint32_t BLOCK_VERSION = 110;
// The compression of sounds with one and with two channels.
constexpr std::uint32_t ADPCM_MONO = 0x0404;
constexpr std::uint32_t ADPCM_STEREO = 0x0808;
// Size of the subtitles, number of lines, and the 4 bytes after the lines.
constexpr std::size_t SUBTITLE_FRAME = 12;
// The first two values of the subtitles stand before what their size counts.
constexpr std::size_t SUBTITLE_SIZE_EXCLUDED = 4;

// Compressed data blocks: per channel a state of 4 bytes and 1024 bytes of codes.
constexpr std::size_t ADPCM_STATE_SIZE = 4;
constexpr std::size_t ADPCM_BLOCK_SIZE = 1028;
// The sample of the state and one per code.
constexpr std::uint32_t ADPCM_BLOCK_FRAMES = 2049;
// Codes of one channel stand in groups of 4 bytes, alternating with the other.
constexpr std::size_t ADPCM_GROUP_SIZE = 4;
constexpr std::int32_t MAX_STEP_INDEX = 88;

constexpr std::array<std::int32_t, 8> ADPCM_INDEX_TABLE{-1, -1, -1, -1, 2, 4, 6, 8};
constexpr std::array<std::int32_t, 89> ADPCM_STEP_TABLE{
    7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,   28,
    31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,  118,
    130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,  494,
    544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878, 2066,
    2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

// Bytes of a compressed data block that stands for uFrames samples per channel;
// the codes of the last 1 or 2 samples (two channels: up to 8) are not stored.
std::size_t AdpcmBlockSize(std::uint32_t uFrames, std::uint32_t uChannels)
{
    const std::size_t uCodes = uFrames < 2 ? 0 : uFrames - 2;
    if (uChannels == 1)
    {
        return ADPCM_STATE_SIZE + std::min<std::size_t>(uCodes / 2, ADPCM_BLOCK_SIZE - ADPCM_STATE_SIZE);
    }
    return std::min((ADPCM_STATE_SIZE * uChannels) + (8 * (uCodes / 8)), ADPCM_BLOCK_SIZE * uChannels);
}

// Decodes one data block into the frames from uFirstFrame on.
bool DecodeAdpcmBlock(std::span<const std::uint8_t> block, std::uint32_t uChannels, std::uint32_t uFrames,
                      std::size_t uFirstFrame, std::vector<std::int16_t>& vecSamples)
{
    const std::size_t uStatesSize = ADPCM_STATE_SIZE * uChannels;
    const std::size_t uStoredCodes = 2 * ((block.size() - uStatesSize) / uChannels);
    for (std::uint32_t c = 0; c < uChannels; ++c)
    {
        const std::size_t uState = ADPCM_STATE_SIZE * c;
        std::int32_t nSample = static_cast<std::int16_t>(block[uState] | (block[uState + 1] << 8U));
        std::int32_t nIndex = block[uState + 2];
        if (nIndex > MAX_STEP_INDEX)
        {
            return false;
        }
        std::size_t uOut = (uFirstFrame * uChannels) + c;
        vecSamples[uOut] = static_cast<std::int16_t>(nSample);
        for (std::size_t n = 0; n + 1 < uFrames; ++n)
        {
            uOut += uChannels;
            if (n < uStoredCodes)
            {
                const std::size_t uByte = n / 2;
                const std::size_t uPos = uStatesSize + ((uByte / ADPCM_GROUP_SIZE) * ADPCM_GROUP_SIZE * uChannels) +
                                         (ADPCM_GROUP_SIZE * c) + (uByte % ADPCM_GROUP_SIZE);
                const std::uint32_t uCode = (n % 2 == 0) ? (block[uPos] & 0x0FU) : (block[uPos] >> 4U);
                const std::int32_t nStep = ADPCM_STEP_TABLE[static_cast<std::size_t>(nIndex)];
                std::int32_t nDifference = nStep >> 3;
                if ((uCode & 4U) != 0)
                {
                    nDifference += nStep;
                }
                if ((uCode & 2U) != 0)
                {
                    nDifference += nStep >> 1;
                }
                if ((uCode & 1U) != 0)
                {
                    nDifference += nStep >> 2;
                }
                nSample = std::clamp((uCode & 8U) != 0 ? nSample - nDifference : nSample + nDifference, -32768, 32767);
                nIndex = std::clamp(nIndex + ADPCM_INDEX_TABLE[uCode & 7U], 0, MAX_STEP_INDEX);
            }
            vecSamples[uOut] = static_cast<std::int16_t>(nSample);
        }
    }
    return true;
}

// Reads the lines from uPos up to uEnd, which must be reached exactly.
bool ReadLines(std::span<const std::uint8_t> block, std::size_t uPos, std::size_t uEnd, std::uint32_t uCount,
               std::vector<SSubtitleLine>& vecLines)
{
    for (std::uint32_t i = 0; i < uCount; ++i)
    {
        if (uEnd - uPos < 4)
        {
            return false;
        }
        SSubtitleLine line{ReadU32(block, uPos), {}};
        uPos += 4;
        std::size_t uTextEnd = uPos;
        while (uTextEnd < uEnd && block[uTextEnd] != 0)
        {
            ++uTextEnd;
        }
        if (uTextEnd == uEnd)
        {
            return false;
        }
        line.strText.assign(block.begin() + static_cast<std::ptrdiff_t>(uPos),
                            block.begin() + static_cast<std::ptrdiff_t>(uTextEnd));
        vecLines.push_back(std::move(line));
        uPos = uTextEnd + 1;
    }
    return uPos == uEnd;
}

} // namespace

std::uint32_t SoundNameId(std::string_view strName)
{
    return Crc32OfText(ToLower(strName));
}

std::uint64_t GetAudioDirectoryEnd(std::span<const std::uint8_t> data)
{
    const std::uint32_t uEntryCount = data.size() < AUDIO_HEADER_SIZE ? 0 : ReadU32(data, 20);
    return AUDIO_HEADER_SIZE + (std::uint64_t{uEntryCount} * ENTRY_SIZE);
}

std::optional<SAudioArchive> ParseAudioArchive(std::span<const std::uint8_t> data, std::uint64_t uFileSize,
                                               std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (data.size() < AUDIO_HEADER_SIZE)
    {
        return Fail("audio archive is too small");
    }
    if (ReadU32(data, 0) != ARCHIVE_VERSION)
    {
        return Fail("audio archive has an unknown version");
    }
    if (ReadU32(data, 8) != AUDIO_HEADER_SIZE)
    {
        return Fail("audio directory does not follow the header");
    }
    SAudioArchive archive{{}, ReadU32(data, 4), ReadU32(data, 16), ReadU32(data, 12)};
    const std::uint32_t uEntryCount = ReadU32(data, 20);
    const std::uint64_t uDirectoryEnd = GetAudioDirectoryEnd(data);
    if (uDirectoryEnd > data.size() || uDirectoryEnd > archive.uDataEnd || archive.uDataEnd > uFileSize)
    {
        return Fail("audio directory and sound data do not fit into the file");
    }
    if (std::uint64_t{archive.uDataEnd} + GetSoundMaterialsSize(archive) != uFileSize)
    {
        return Fail("sound material table does not match the file size");
    }

    archive.vecEntries.reserve(uEntryCount);
    for (std::uint32_t i = 0; i < uEntryCount; ++i)
    {
        const std::size_t uPos = AUDIO_HEADER_SIZE + (std::size_t{i} * ENTRY_SIZE);
        const SAudioEntry entry{ReadU32(data, uPos), ReadU32(data, uPos + 4), ReadU32(data, uPos + 8),
                                ReadF32(data, uPos + 12), ReadF32(data, uPos + 16)};
        if (entry.uOffset < uDirectoryEnd || std::uint64_t{entry.uOffset} + entry.uLength > archive.uDataEnd)
        {
            return Fail("sound block lies outside the sound data");
        }
        archive.vecEntries.push_back(entry);
    }
    return archive;
}

std::size_t GetSoundHeaderSize(std::span<const std::uint8_t> data)
{
    return data.size() < SOUND_HEADER_SIZE ? SOUND_HEADER_SIZE : ReadU32(data, 8);
}

std::optional<SSoundBlock> ParseSoundBlock(std::span<const std::uint8_t> data, const SAudioEntry& entry,
                                           std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (std::min<std::size_t>(data.size(), entry.uLength) < SOUND_HEADER_SIZE)
    {
        return Fail("sound block is too small");
    }
    if (data[0] != 'W' || data[1] != 'B' || data[2] != 'O' || data[3] != 'R')
    {
        return Fail("sound block has no WBOR mark");
    }
    if (ReadU32(data, 4) != BLOCK_VERSION)
    {
        return Fail("sound block has an unknown version");
    }
    const std::uint32_t uHeaderSize = ReadU32(data, 8);
    const std::uint32_t uCompression = ReadU32(data, 12);
    const std::uint32_t uStoredSize = ReadU32(data, 16);
    if (uHeaderSize < SOUND_HEADER_SIZE || std::uint64_t{uHeaderSize} + uStoredSize != entry.uLength)
    {
        return Fail("sound block header and data do not match the block length");
    }
    if (uHeaderSize > data.size())
    {
        return Fail("sound block header is not complete");
    }

    SSoundBlock sound{ReadU32(data, 24),           data[28],    data[29],          data[30] != 0,
                      entry.uOffset + uHeaderSize, uStoredSize, ReadU32(data, 20), {}};
    if (data[30] > 1 || sound.bCompressed != (uCompression != 0) ||
        (uCompression != 0 && uCompression != ADPCM_MONO && uCompression != ADPCM_STEREO))
    {
        return Fail("sound block has an unknown compression");
    }
    if (sound.uChannels != 1 && sound.uChannels != 2)
    {
        return Fail("sound block has an unknown number of channels");
    }
    if ((uCompression == ADPCM_MONO && sound.uChannels != 1) || (uCompression == ADPCM_STEREO && sound.uChannels != 2))
    {
        return Fail("compression of the sound block does not match its channels");
    }
    if ((sound.uBitsPerSample != 8 && sound.uBitsPerSample != 16) || (sound.bCompressed && sound.uBitsPerSample != 16))
    {
        return Fail("sound block has an unknown sample size");
    }
    if (sound.uSampleRate == 0)
    {
        return Fail("sound block has no sample rate");
    }
    if (!sound.bCompressed && uStoredSize != sound.uUnpackedSize)
    {
        return Fail("uncompressed sound data does not match its unpacked size");
    }

    // Subtitles stand in the block header behind its fixed part.
    const std::uint32_t uSubtitleOffset = ReadU32(data, 32);
    if (uHeaderSize == SOUND_HEADER_SIZE)
    {
        if (uSubtitleOffset != 0)
        {
            return Fail("subtitles lie outside the block header");
        }
        return sound;
    }
    if (uSubtitleOffset != SOUND_HEADER_SIZE || uHeaderSize < SOUND_HEADER_SIZE + SUBTITLE_FRAME ||
        ReadU32(data, SOUND_HEADER_SIZE) != uHeaderSize - SOUND_HEADER_SIZE - SUBTITLE_SIZE_EXCLUDED)
    {
        return Fail("subtitles do not match the block header");
    }
    const std::uint32_t uLineCount = ReadU32(data, SOUND_HEADER_SIZE + 4);
    if (!ReadLines(data, SOUND_HEADER_SIZE + 8, uHeaderSize - 4, uLineCount, sound.vecLines))
    {
        return Fail("subtitle lines do not fill their area");
    }
    return sound;
}

std::size_t GetSoundMaterialsSize(const SAudioArchive& archive)
{
    return std::size_t{archive.uMaterialRecordCount} * MATERIAL_RECORD_SIZE;
}

std::optional<std::vector<SSoundMaterialRecord>>
ParseSoundMaterials(std::span<const std::uint8_t> data, const SAudioArchive& archive, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (data.size() != GetSoundMaterialsSize(archive))
    {
        return Fail("sound material table is not complete");
    }
    std::unordered_set<std::uint32_t> setSoundIds;
    for (const SAudioEntry& entry : archive.vecEntries)
    {
        setSoundIds.insert(entry.uSoundId);
    }

    std::vector<SSoundMaterialRecord> vecRecords;
    vecRecords.reserve(archive.uMaterialRecordCount);
    for (std::uint32_t i = 0; i < archive.uMaterialRecordCount; ++i)
    {
        const std::size_t uPos = std::size_t{i} * MATERIAL_RECORD_SIZE;
        SSoundMaterialRecord record{
            ReadU32(data, uPos), ReadU32(data, uPos + 4), ReadU32(data, uPos + 8), ReadF32(data, uPos + 12), {}};
        if (record.uFirstMaterial > record.uSecondMaterial)
        {
            return Fail("sound materials of a record are not in order");
        }
        const std::uint32_t uFirstSlots = record.uFlags & SLOT_COUNT_MASK;
        if ((uFirstSlots != 1 && uFirstSlots != 2) || (record.uFlags & ~(SLOT_COUNT_MASK | THIRD_SLOT_FLAG)) != 0 ||
            ReadU32(data, uPos + 16) != 0)
        {
            return Fail("sound material record has unknown flags");
        }
        for (std::size_t uSlot = 0; uSlot < SLOT_COUNT; ++uSlot)
        {
            SSoundSlot& slot = record.slots[uSlot];
            slot.bUsed = uSlot < 2 ? uSlot < uFirstSlots : (record.uFlags & THIRD_SLOT_FLAG) != 0;
            slot.uSoundId = ReadU32(data, uPos + SLOT_IDS_OFFSET + (4 * uSlot));
            for (std::size_t v = 0; v < SLOT_VALUES; ++v)
            {
                slot.flValues[v] = ReadF32(data, uPos + SLOT_VALUES_OFFSET + (4 * ((uSlot * SLOT_VALUES) + v)));
            }
            if (slot.bUsed && !setSoundIds.contains(slot.uSoundId))
            {
                return Fail("sound material record names a sound which is not in the archive");
            }
            if (!slot.bUsed && slot.uSoundId != 0)
            {
                return Fail("unused slot of a sound material record names a sound");
            }
        }
        vecRecords.push_back(record);
    }
    return vecRecords;
}

std::uint32_t GetFrameCount(const SSoundBlock& sound)
{
    // Unpacked compressed sounds have 16 bit samples.
    const std::uint32_t uBytesPerSample = sound.bCompressed ? 2 : sound.uBitsPerSample / 8;
    return sound.uUnpackedSize / (uBytesPerSample * sound.uChannels);
}

double GetSeconds(const SSoundBlock& sound)
{
    return static_cast<double>(GetFrameCount(sound)) / static_cast<double>(sound.uSampleRate);
}

std::optional<std::size_t> FindSubtitleLine(const SSoundBlock& sound, double dSeconds)
{
    if (sound.vecLines.empty())
    {
        return std::nullopt;
    }
    std::size_t uLine = 0;
    double dNextStart = 0.0;
    for (std::size_t i = 0; i + 1 < sound.vecLines.size(); ++i)
    {
        dNextStart += sound.vecLines[i].uDuration * SUBTITLE_SECONDS_PER_UNIT;
        if (dSeconds < dNextStart)
        {
            break;
        }
        uLine = i + 1;
    }
    return uLine;
}

std::optional<std::vector<std::int16_t>> DecodeSamples(std::span<const std::uint8_t> stored, const SSoundBlock& sound,
                                                       std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (stored.size() != sound.uDataSize)
    {
        return Fail("sound data is not complete");
    }
    const std::uint32_t uFrames = GetFrameCount(sound);
    std::vector<std::int16_t> vecSamples(std::size_t{uFrames} * sound.uChannels);

    if (!sound.bCompressed)
    {
        for (std::size_t i = 0; i < vecSamples.size(); ++i)
        {
            // 8 bit samples are unsigned, 16 bit ones signed.
            vecSamples[i] = sound.uBitsPerSample == 8
                                ? static_cast<std::int16_t>((stored[i] - 128) * 256)
                                : static_cast<std::int16_t>(stored[2 * i] | (stored[(2 * i) + 1] << 8U));
        }
        return vecSamples;
    }

    // All data blocks but the last are full.
    const std::uint32_t uBlocks = (uFrames + ADPCM_BLOCK_FRAMES - 1) / ADPCM_BLOCK_FRAMES;
    const std::size_t uFullSize = ADPCM_BLOCK_SIZE * sound.uChannels;
    const std::uint32_t uLastFrames = uFrames - ((uBlocks - 1) * ADPCM_BLOCK_FRAMES);
    if (uBlocks == 0
            ? !stored.empty()
            : (std::size_t{uBlocks - 1} * uFullSize) + AdpcmBlockSize(uLastFrames, sound.uChannels) != stored.size())
    {
        return Fail("compressed sound data does not match its unpacked size");
    }
    for (std::uint32_t b = 0; b < uBlocks; ++b)
    {
        const std::size_t uStart = b * uFullSize;
        const std::span<const std::uint8_t> block = stored.subspan(uStart, std::min(uFullSize, stored.size() - uStart));
        const std::uint32_t uBlockFrames = b + 1 < uBlocks ? ADPCM_BLOCK_FRAMES : uLastFrames;
        if (!DecodeAdpcmBlock(block, sound.uChannels, uBlockFrames, std::size_t{b} * ADPCM_BLOCK_FRAMES, vecSamples))
        {
            return Fail("compressed sound data has an unknown step index");
        }
    }
    return vecSamples;
}

} // namespace amber::formats
