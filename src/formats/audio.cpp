/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio.cpp
 * Purpose: Parsing and validation of audio archives and their sound blocks.
 * Source:  Format derived from our own analysis, see docs/formats/audio.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/audio.hpp"

#include "formats/binary_read.hpp"

#include <cstddef>

namespace amber::formats
{

namespace
{

constexpr std::size_t HEADER_SIZE = 24;
// First value of every archive, probably the version of the format.
constexpr std::uint32_t ARCHIVE_VERSION = 0x150;
constexpr std::size_t ENTRY_SIZE = 56;
constexpr std::size_t MATERIAL_RECORD_SIZE = 152;

constexpr std::size_t BLOCK_HEADER_SIZE = 36;
constexpr std::uint32_t BLOCK_VERSION = 110;
// The compression of sounds with one and with two channels.
constexpr std::uint32_t ADPCM_MONO = 0x0404;
constexpr std::uint32_t ADPCM_STEREO = 0x0808;
// Size of the subtitles, number of lines, and the 4 bytes after the lines.
constexpr std::size_t SUBTITLE_FRAME = 12;
// The first two values of the subtitles stand before what their size counts.
constexpr std::size_t SUBTITLE_SIZE_EXCLUDED = 4;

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

std::optional<SAudioArchive> ParseAudioArchive(std::span<const std::uint8_t> data, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (data.size() < HEADER_SIZE)
    {
        return Fail("audio archive is too small");
    }
    if (ReadU32(data, 0) != ARCHIVE_VERSION)
    {
        return Fail("audio archive has an unknown version");
    }
    if (ReadU32(data, 8) != HEADER_SIZE)
    {
        return Fail("audio directory does not follow the header");
    }
    SAudioArchive archive{{}, ReadU32(data, 4), ReadU32(data, 16), ReadU32(data, 12)};
    const std::uint32_t uEntryCount = ReadU32(data, 20);
    const std::uint64_t uDirectoryEnd = HEADER_SIZE + (std::uint64_t{uEntryCount} * ENTRY_SIZE);
    if (uDirectoryEnd > archive.uDataEnd || archive.uDataEnd > data.size())
    {
        return Fail("audio directory and sound data do not fit into the file");
    }
    if (archive.uDataEnd + (std::uint64_t{archive.uMaterialRecordCount} * MATERIAL_RECORD_SIZE) != data.size())
    {
        return Fail("sound material table does not match the file size");
    }

    archive.vecEntries.reserve(uEntryCount);
    for (std::uint32_t i = 0; i < uEntryCount; ++i)
    {
        const std::size_t uPos = HEADER_SIZE + (std::size_t{i} * ENTRY_SIZE);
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

std::optional<SSoundBlock> ParseSoundBlock(std::span<const std::uint8_t> data, const SAudioEntry& entry,
                                           std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (std::uint64_t{entry.uOffset} + entry.uLength > data.size())
    {
        return Fail("sound block lies outside the archive");
    }
    const std::span<const std::uint8_t> block = data.subspan(entry.uOffset, entry.uLength);
    if (block.size() < BLOCK_HEADER_SIZE)
    {
        return Fail("sound block is too small");
    }
    if (block[0] != 'W' || block[1] != 'B' || block[2] != 'O' || block[3] != 'R')
    {
        return Fail("sound block has no WBOR mark");
    }
    if (ReadU32(block, 4) != BLOCK_VERSION)
    {
        return Fail("sound block has an unknown version");
    }
    const std::uint32_t uHeaderSize = ReadU32(block, 8);
    const std::uint32_t uCompression = ReadU32(block, 12);
    const std::uint32_t uStoredSize = ReadU32(block, 16);
    if (uHeaderSize < BLOCK_HEADER_SIZE || std::uint64_t{uHeaderSize} + uStoredSize != block.size())
    {
        return Fail("sound block header and data do not match the block length");
    }

    SSoundBlock sound{ReadU32(block, 24),          block[28],   block[29],          block[30] != 0,
                      entry.uOffset + uHeaderSize, uStoredSize, ReadU32(block, 20), {}};
    if (block[30] > 1 || sound.bCompressed != (uCompression != 0) ||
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
    const std::uint32_t uSubtitleOffset = ReadU32(block, 32);
    if (uHeaderSize == BLOCK_HEADER_SIZE)
    {
        if (uSubtitleOffset != 0)
        {
            return Fail("subtitles lie outside the block header");
        }
        return sound;
    }
    if (uSubtitleOffset != BLOCK_HEADER_SIZE || uHeaderSize < BLOCK_HEADER_SIZE + SUBTITLE_FRAME ||
        ReadU32(block, BLOCK_HEADER_SIZE) != uHeaderSize - BLOCK_HEADER_SIZE - SUBTITLE_SIZE_EXCLUDED)
    {
        return Fail("subtitles do not match the block header");
    }
    const std::uint32_t uLineCount = ReadU32(block, BLOCK_HEADER_SIZE + 4);
    if (!ReadLines(block, BLOCK_HEADER_SIZE + 8, uHeaderSize - 4, uLineCount, sound.vecLines))
    {
        return Fail("subtitle lines do not fill their area");
    }
    return sound;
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

} // namespace amber::formats
