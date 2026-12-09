/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio_test.cpp
 * Purpose: Tests of reading audio archives and their sound blocks with
 *          synthetic data, of decoding their samples, and of reading the
 *          sound material table.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/audio.hpp"
#include "support/byte_builder.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using amber::formats::DecodeSamples;
using amber::formats::ParseAudioArchive;
using amber::formats::ParseSoundBlock;
using amber::formats::ParseSoundMaterials;
using amber::formats::SAudioEntry;
using amber::tests::AppendF32;
using amber::tests::AppendText;
using amber::tests::AppendU32;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t HEADER = 24;
constexpr std::size_t ENTRY = 56;
constexpr std::size_t BLOCK_HEADER = 36;

struct SBlockSpec
{
    std::uint32_t uCompression = 0;
    std::uint32_t uSampleRate = 22050;
    std::uint8_t uBits = 16;
    std::uint8_t uChannels = 1;
    std::uint32_t uStoredSize = 8;
    std::uint32_t uUnpackedSize = 8;
    // Each line: duration and text.
    std::vector<std::pair<std::uint32_t, std::string>> vecLines;
    // The stored sound data; filler bytes of uStoredSize if empty.
    std::vector<std::uint8_t> vecSoundData;
};

std::vector<std::uint8_t> MakeBlock(const SBlockSpec& spec)
{
    std::vector<std::uint8_t> vecSubtitles;
    if (!spec.vecLines.empty())
    {
        AppendU32(vecSubtitles, 0); // size, set below
        AppendU32(vecSubtitles, static_cast<std::uint32_t>(spec.vecLines.size()));
        for (const auto& [uDuration, strText] : spec.vecLines)
        {
            AppendU32(vecSubtitles, uDuration);
            AppendText(vecSubtitles, strText);
            vecSubtitles.push_back(0);
        }
        AppendU32(vecSubtitles, 0x000B0033); // the bytes after the lines
        SetU32(vecSubtitles, 0, static_cast<std::uint32_t>(vecSubtitles.size() - 4));
    }
    const auto uHeaderSize = static_cast<std::uint32_t>(BLOCK_HEADER + vecSubtitles.size());

    std::vector<std::uint8_t> vecBlock;
    AppendText(vecBlock, "WBOR");
    for (const std::uint32_t uValue :
         {110U, uHeaderSize, spec.uCompression, spec.uStoredSize, spec.uUnpackedSize, spec.uSampleRate})
    {
        AppendU32(vecBlock, uValue);
    }
    vecBlock.push_back(spec.uBits);
    vecBlock.push_back(spec.uChannels);
    vecBlock.push_back(spec.uCompression != 0 ? 1 : 0);
    vecBlock.push_back(0);
    AppendU32(vecBlock, vecSubtitles.empty() ? 0U : 36U);
    vecBlock.insert(vecBlock.end(), vecSubtitles.begin(), vecSubtitles.end());
    if (spec.vecSoundData.empty())
    {
        vecBlock.resize(vecBlock.size() + spec.uStoredSize, 0x11);
    }
    else
    {
        SetU32(vecBlock, 16, static_cast<std::uint32_t>(spec.vecSoundData.size()));
        vecBlock.insert(vecBlock.end(), spec.vecSoundData.begin(), spec.vecSoundData.end());
    }
    return vecBlock;
}

// An archive with the blocks and one entry per block, IDs 100, 101 and so on,
// and an optional sound material table.
std::vector<std::uint8_t> MakeArchive(const std::vector<std::vector<std::uint8_t>>& vecBlocks,
                                      std::uint32_t uMaterialRecords = 0)
{
    const auto uCount = static_cast<std::uint32_t>(vecBlocks.size());
    std::size_t uOffset = HEADER + (uCount * ENTRY);
    std::size_t uDataEnd = uOffset;
    for (const auto& vecBlock : vecBlocks)
    {
        uDataEnd += vecBlock.size();
    }

    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue :
         {0x150U, uCount, 24U, uMaterialRecords, static_cast<std::uint32_t>(uDataEnd), uCount})
    {
        AppendU32(vecData, uValue);
    }
    for (std::uint32_t i = 0; i < uCount; ++i)
    {
        AppendU32(vecData, 100 + i);
        AppendU32(vecData, static_cast<std::uint32_t>(uOffset));
        AppendU32(vecData, static_cast<std::uint32_t>(vecBlocks[i].size()));
        AppendF32(vecData, 0.25F);
        AppendF32(vecData, -6.0F);
        vecData.insert(vecData.end(), vecBlocks[i].begin(), vecBlocks[i].begin() + BLOCK_HEADER);
        uOffset += vecBlocks[i].size();
    }
    for (const auto& vecBlock : vecBlocks)
    {
        vecData.insert(vecData.end(), vecBlock.begin(), vecBlock.end());
    }
    vecData.resize(vecData.size() + (uMaterialRecords * 152), 0);
    return vecData;
}

std::string ArchiveError(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    return ParseAudioArchive(vecData, strError) ? "" : strError;
}

std::string BlockError(const SBlockSpec& spec)
{
    const auto vecData = MakeArchive({MakeBlock(spec)});
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    return ParseSoundBlock(vecData, archive->vecEntries[0], strError) ? "" : strError;
}

// Decodes the samples of a block with the spec; the error if that fails.
std::vector<std::int16_t> Decode(const SBlockSpec& spec, std::string& strError)
{
    const auto vecData = MakeArchive({MakeBlock(spec)});
    strError.clear();
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    const auto sound = ParseSoundBlock(vecData, archive->vecEntries[0], strError);
    REQUIRE(sound.has_value());
    return DecodeSamples(vecData, *sound, strError).value_or(std::vector<std::int16_t>{});
}

} // namespace

TEST_CASE("an audio archive lists its entries with their blocks")
{
    const auto vecData = MakeArchive({MakeBlock({}), MakeBlock({.uStoredSize = 16, .uUnpackedSize = 16})}, 2);
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    CHECK(archive->uBlockCount == 2);
    CHECK(archive->uMaterialRecordCount == 2);
    REQUIRE(archive->vecEntries.size() == 2);
    const SAudioEntry& entry = archive->vecEntries[1];
    CHECK(entry.uSoundId == 101);
    CHECK(entry.uOffset == HEADER + (2 * ENTRY) + BLOCK_HEADER + 8);
    CHECK(entry.uLength == BLOCK_HEADER + 16);
    CHECK(entry.flFirstValue == 0.25F);
    CHECK(entry.flSecondValue == -6.0F);
    CHECK(archive->uDataEnd == entry.uOffset + entry.uLength);
}

TEST_CASE("damaged audio archives are rejected with a reason")
{
    const auto vecGood = MakeArchive({MakeBlock({})});
    CHECK(ArchiveError(vecGood).empty());
    CHECK(ArchiveError({vecGood.begin(), vecGood.begin() + 20}) == "audio archive is too small");

    auto vecData = vecGood;
    SetU32(vecData, 0, 0x140);
    CHECK(ArchiveError(vecData) == "audio archive has an unknown version");
    vecData = vecGood;
    SetU32(vecData, 8, 28);
    CHECK(ArchiveError(vecData) == "audio directory does not follow the header");
    vecData = vecGood;
    SetU32(vecData, 20, 1000);
    CHECK(ArchiveError(vecData) == "audio directory and sound data do not fit into the file");
    vecData = vecGood;
    SetU32(vecData, 12, 1);
    CHECK(ArchiveError(vecData) == "sound material table does not match the file size");
    vecData = vecGood;
    SetU32(vecData, HEADER + 8, 1000);
    CHECK(ArchiveError(vecData) == "sound block lies outside the sound data");
    vecData = vecGood;
    SetU32(vecData, HEADER + 4, 0);
    CHECK(ArchiveError(vecData) == "sound block lies outside the sound data");
}

TEST_CASE("a sound block gives its format and the place of its data")
{
    const auto vecData = MakeArchive(
        {MakeBlock({.uSampleRate = 11025, .uBits = 8, .uChannels = 2, .uStoredSize = 4410, .uUnpackedSize = 4410})});
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    const auto sound = ParseSoundBlock(vecData, archive->vecEntries[0], strError);
    REQUIRE(sound.has_value());
    CHECK(sound->uSampleRate == 11025);
    CHECK(sound->uBitsPerSample == 8);
    CHECK(sound->uChannels == 2);
    CHECK_FALSE(sound->bCompressed);
    CHECK(sound->uDataOffset == archive->vecEntries[0].uOffset + BLOCK_HEADER);
    CHECK(sound->uDataSize == 4410);
    CHECK(sound->vecLines.empty());
    CHECK(amber::formats::GetFrameCount(*sound) == 2205);
    CHECK(amber::formats::GetSeconds(*sound) == doctest::Approx(0.2));
}

TEST_CASE("a compressed sound block counts its unpacked 16 bit samples")
{
    const auto vecData = MakeArchive(
        {MakeBlock({.uCompression = 0x0808, .uChannels = 2, .uStoredSize = 1028, .uUnpackedSize = 2049 * 4})});
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    const auto sound = ParseSoundBlock(vecData, archive->vecEntries[0], strError);
    REQUIRE(sound.has_value());
    CHECK(sound->bCompressed);
    CHECK(sound->uDataSize == 1028);
    CHECK(amber::formats::GetFrameCount(*sound) == 2049);
}

TEST_CASE("a sound block reads its subtitle lines")
{
    const auto vecData = MakeArchive({MakeBlock({.vecLines = {{12, "Listen"}, {20, "Watch the corners"}}})});
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    const auto sound = ParseSoundBlock(vecData, archive->vecEntries[0], strError);
    REQUIRE(sound.has_value());
    REQUIRE(sound->vecLines.size() == 2);
    CHECK(sound->vecLines[0].uDuration == 12);
    CHECK(sound->vecLines[0].strText == "Listen");
    CHECK(sound->vecLines[1].uDuration == 20);
    CHECK(sound->vecLines[1].strText == "Watch the corners");
    // The data starts behind the subtitles.
    CHECK(sound->uDataOffset + sound->uDataSize == archive->vecEntries[0].uOffset + archive->vecEntries[0].uLength);
}

TEST_CASE("damaged sound blocks are rejected with a reason")
{
    CHECK(BlockError({}).empty());
    CHECK(BlockError({.uCompression = 0x0303}) == "sound block has an unknown compression");
    CHECK(BlockError({.uChannels = 3}) == "sound block has an unknown number of channels");
    CHECK(BlockError({.uCompression = 0x0808, .uChannels = 1}) ==
          "compression of the sound block does not match its channels");
    CHECK(BlockError({.uBits = 12}) == "sound block has an unknown sample size");
    CHECK(BlockError({.uCompression = 0x0404, .uBits = 8}) == "sound block has an unknown sample size");
    CHECK(BlockError({.uSampleRate = 0}) == "sound block has no sample rate");
    CHECK(BlockError({.uUnpackedSize = 9}) == "uncompressed sound data does not match its unpacked size");

    const auto vecGood = MakeArchive({MakeBlock({.vecLines = {{5, "One"}}})});
    const std::size_t uBlock = HEADER + ENTRY;
    const auto ErrorWith = [&vecGood](std::size_t uOffset, std::uint32_t uValue)
    {
        auto vecData = vecGood;
        SetU32(vecData, uOffset, uValue);
        std::string strError;
        const auto archive = ParseAudioArchive(vecData, strError);
        REQUIRE(archive.has_value());
        return ParseSoundBlock(vecData, archive->vecEntries[0], strError) ? "" : strError;
    };
    CHECK(ErrorWith(uBlock, 0x524F4258).find("WBOR") != std::string::npos);
    CHECK(ErrorWith(uBlock + 4, 111) == "sound block has an unknown version");
    CHECK(ErrorWith(uBlock + 8, 40) == "sound block header and data do not match the block length");
    CHECK(ErrorWith(uBlock + 32, 0) == "subtitles do not match the block header");
    CHECK(ErrorWith(uBlock + BLOCK_HEADER, 3) == "subtitles do not match the block header");
    CHECK(ErrorWith(uBlock + BLOCK_HEADER + 4, 2) == "subtitle lines do not fill their area");

    // A block without subtitles must not point to any.
    const auto vecPlain = MakeArchive({MakeBlock({})});
    auto vecData = vecPlain;
    SetU32(vecData, uBlock + 32, 36);
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    CHECK_FALSE(ParseSoundBlock(vecData, archive->vecEntries[0], strError));
    CHECK(strError == "subtitles lie outside the block header");
}

TEST_CASE("uncompressed samples are read as 16 bit samples")
{
    std::string strError;
    const auto vecWide =
        Decode({.uStoredSize = 4, .uUnpackedSize = 4, .vecSoundData = {0x34, 0x12, 0x00, 0x80}}, strError);
    CHECK(strError.empty());
    CHECK(vecWide == std::vector<std::int16_t>{0x1234, -32768});

    const auto vecNarrow = Decode(
        {.uBits = 8, .uChannels = 2, .uStoredSize = 4, .uUnpackedSize = 4, .vecSoundData = {0x80, 0x00, 0xFF, 0x81}},
        strError);
    CHECK(strError.empty());
    CHECK(vecNarrow == std::vector<std::int16_t>{0, -32768, 32512, 256});
}

TEST_CASE("compressed samples are decoded as IMA ADPCM")
{
    // Sample 1000 and step index 0, then the codes 0, 7, 8 and 0, low half first.
    // 6 samples need 5 codes; the last one is not stored and repeats.
    std::string strError;
    const auto vecMono =
        Decode({.uCompression = 0x0404, .uUnpackedSize = 6 * 2, .vecSoundData = {0xE8, 0x03, 0x00, 0x00, 0x70, 0x08}},
               strError);
    CHECK(strError.empty());
    CHECK(vecMono == std::vector<std::int16_t>{1000, 1000, 1011, 1009, 1010, 1010});
}

TEST_CASE("compressed stereo samples alternate in groups of 4 bytes")
{
    // 10 samples per channel need 9 codes each; 8 are stored.
    const std::vector<std::uint8_t> vecData{
        0x00, 0x00, 0x00, 0x00, 0x0C, 0xFE, 0x00, 0x00, // left 0, right -500
        0x07, 0x00, 0x00, 0x00,                         // left: 7, then 0
        0x0F, 0x00, 0x00, 0x00,                         // right: 15, then 0
    };
    std::string strError;
    const auto vecSamples =
        Decode({.uCompression = 0x0808, .uChannels = 2, .uUnpackedSize = 10 * 4, .vecSoundData = vecData}, strError);
    CHECK(strError.empty());
    REQUIRE(vecSamples.size() == 20);
    std::vector<std::int16_t> vecLeft;
    std::vector<std::int16_t> vecRight;
    for (std::size_t i = 0; i < vecSamples.size(); i += 2)
    {
        vecLeft.push_back(vecSamples[i]);
        vecRight.push_back(vecSamples[i + 1]);
    }
    CHECK(vecLeft == std::vector<std::int16_t>{0, 11, 13, 14, 15, 16, 17, 18, 19, 19});
    CHECK(vecRight == std::vector<std::int16_t>{-500, -511, -509, -508, -507, -506, -505, -504, -503, -503});
}

TEST_CASE("each compressed data block starts from its own state")
{
    // A full data block holding 5 throughout, then one of 3 samples at -7.
    std::vector<std::uint8_t> vecData(1028, 0);
    vecData[0] = 5;
    vecData.insert(vecData.end(), {0xF9, 0xFF, 88, 0});
    std::string strError;
    const auto vecSamples =
        Decode({.uCompression = 0x0404, .uUnpackedSize = (2049 + 3) * 2, .vecSoundData = vecData}, strError);
    CHECK(strError.empty());
    REQUIRE(vecSamples.size() == 2052);
    CHECK(vecSamples[0] == 5);
    CHECK(vecSamples[2048] == 5);
    CHECK(vecSamples[2049] == -7);
    CHECK(vecSamples[2051] == -7);
}

TEST_CASE("damaged compressed data is rejected with a reason")
{
    std::string strError;
    CHECK(Decode({.uCompression = 0x0404, .uUnpackedSize = 6 * 2, .vecSoundData = {0, 0, 0, 0, 0}}, strError).empty());
    CHECK(strError == "compressed sound data does not match its unpacked size");
    CHECK(Decode({.uCompression = 0x0404, .uUnpackedSize = 6 * 2, .vecSoundData = {0, 0, 89, 0, 0, 0}}, strError)
              .empty());
    CHECK(strError == "compressed sound data has an unknown step index");
}

namespace
{

constexpr std::size_t RECORD = 152;

// An archive of the sounds 100 and 101 with two records: the materials 7 and 9
// with sound 101 in slot 0, and 3 and 3 with 100, 101 and 100 in all slots.
std::vector<std::uint8_t> MakeMaterialArchive()
{
    auto vecData = MakeArchive({MakeBlock({}), MakeBlock({})}, 2);
    const std::size_t uTable = vecData.size() - (2 * RECORD);
    for (const auto& [uOffset, uValue] : std::initializer_list<std::pair<std::size_t, std::uint32_t>>{
             {0, 7},
             {4, 9},
             {8, 1},
             {12, std::bit_cast<std::uint32_t>(0.35F)},
             {20, 101},
             {32, std::bit_cast<std::uint32_t>(0.5F)},
             {RECORD + 0, 3},
             {RECORD + 4, 3},
             {RECORD + 8, 0x82},
             {RECORD + 20, 100},
             {RECORD + 24, 101},
             {RECORD + 28, 100},
             {RECORD + 32 + (2 * 40) + (9 * 4), std::bit_cast<std::uint32_t>(0.2F)},
         })
    {
        SetU32(vecData, uTable + uOffset, uValue);
    }
    return vecData;
}

std::string MaterialError(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    return ParseSoundMaterials(vecData, *archive, strError) ? "" : strError;
}

} // namespace

TEST_CASE("the sound material table names the sounds of pairs of materials")
{
    const auto vecData = MakeMaterialArchive();
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    const auto records = ParseSoundMaterials(vecData, *archive, strError);
    REQUIRE(records.has_value());
    REQUIRE(records->size() == 2);

    const auto& first = (*records)[0];
    CHECK(first.uFirstMaterial == 7);
    CHECK(first.uSecondMaterial == 9);
    CHECK(first.flValue == 0.35F);
    CHECK(first.slots[0].bUsed);
    CHECK(first.slots[0].uSoundId == 101);
    CHECK(first.slots[0].flValues[0] == 0.5F);
    CHECK_FALSE(first.slots[1].bUsed);
    CHECK_FALSE(first.slots[2].bUsed);

    const auto& second = (*records)[1];
    CHECK(second.slots[1].bUsed);
    CHECK(second.slots[1].uSoundId == 101);
    CHECK(second.slots[2].bUsed);
    CHECK(second.slots[2].uSoundId == 100);
    CHECK(second.slots[2].flValues[9] == 0.2F);
}

TEST_CASE("an archive without a sound material table has no records")
{
    const auto vecData = MakeArchive({MakeBlock({})});
    std::string strError;
    const auto archive = ParseAudioArchive(vecData, strError);
    REQUIRE(archive.has_value());
    const auto records = ParseSoundMaterials(vecData, *archive, strError);
    REQUIRE(records.has_value());
    CHECK(records->empty());
}

TEST_CASE("damaged sound material records are rejected with a reason")
{
    const auto vecGood = MakeMaterialArchive();
    CHECK(MaterialError(vecGood).empty());
    const std::size_t uTable = vecGood.size() - (2 * RECORD);
    const auto ErrorWith = [&vecGood](std::size_t uOffset, std::uint32_t uValue)
    {
        auto vecData = vecGood;
        SetU32(vecData, uOffset, uValue);
        return MaterialError(vecData);
    };
    CHECK(ErrorWith(uTable, 10) == "sound materials of a record are not in order");
    CHECK(ErrorWith(uTable + 8, 3) == "sound material record has unknown flags");
    CHECK(ErrorWith(uTable + 8, 0x101) == "sound material record has unknown flags");
    CHECK(ErrorWith(uTable + 16, 1) == "sound material record has unknown flags");
    CHECK(ErrorWith(uTable + 20, 102) == "sound material record names a sound which is not in the archive");
    CHECK(ErrorWith(uTable + 24, 100) == "unused slot of a sound material record names a sound");
}
