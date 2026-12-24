/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_list_test.cpp
 * Purpose: Tests of reading an audio archive for the tools, of the rows of its
 *          sounds and of the description of a sound.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/audio_archive.hpp"
#include "support/byte_builder.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/files.hpp"
#include "toolkit/sound_collection.hpp"
#include "toolkit/sound_list.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace audio = amber::tests::audio;
namespace toolkit = amber::toolkit;
using amber::tests::SetU32;

namespace
{

constexpr std::size_t RECORD = 152;

// Sound 100 mono with two subtitle lines, 101 compressed stereo, 102 with a
// damaged block; one record of the material table plays 101 for the materials 7
// and 9.
toolkit::SAudioFile ReadTestArchive(const amber::tests::CTemporaryFolder& folder)
{
    auto vecData = audio::MakeArchive(
        {audio::MakeBlock({.vecLines = {{12, "Listen"}, {20, "Watch the corners"}}}),
         audio::MakeBlock({.uCompression = 0x0808, .uChannels = 2, .uStoredSize = 1028, .uUnpackedSize = 2049 * 4}),
         audio::MakeBlock({})},
        1);
    const std::size_t uThirdBlock = vecData.size() - RECORD - (audio::BLOCK_HEADER + 8);
    SetU32(vecData, uThirdBlock + 4, 111);
    const std::size_t uTable = vecData.size() - RECORD;
    SetU32(vecData, uTable, 7);
    SetU32(vecData, uTable + 4, 9);
    SetU32(vecData, uTable + 8, 1);
    SetU32(vecData, uTable + 20, 101);

    const auto path = folder.Get() / "Test.tpa";
    std::string strError;
    REQUIRE(toolkit::WriteWholeFile(path, vecData, strError));
    auto audioFile = toolkit::ReadAudioFile(path, strError);
    REQUIRE_MESSAGE(audioFile.has_value(), strError);
    return std::move(*audioFile);
}

toolkit::SSoundNames MakeNames()
{
    toolkit::SSoundNames names;
    names.sounds[100] = {"annecaution1", {{"jr", "VocalAnne.A00"}}};
    names.materials[7] = "metal soft";
    return names;
}

std::vector<std::size_t> Indexes(const std::vector<toolkit::SSoundRow>& rows)
{
    std::vector<std::size_t> vecIndexes;
    for (const toolkit::SSoundRow& row : rows)
    {
        vecIndexes.push_back(row.place.uIndex);
    }
    return vecIndexes;
}

std::vector<std::string> Titles(const toolkit::SEntryDetails& details)
{
    std::vector<std::string> vecTitles;
    for (const toolkit::SEntrySection& section : details.vecSections)
    {
        vecTitles.push_back(section.strTitle);
    }
    return vecTitles;
}

const std::string& FieldValue(const toolkit::SEntryDetails& details, const std::string& strLabel)
{
    static const std::string strMissing = "(missing)";
    for (const toolkit::SEntrySection& section : details.vecSections)
    {
        for (const toolkit::SEntryField& field : section.vecFields)
        {
            if (field.strLabel == strLabel)
            {
                return field.strValue;
            }
        }
    }
    return strMissing;
}

} // namespace

TEST_CASE("an audio file keeps damaged blocks as errors")
{
    const amber::tests::CTemporaryFolder folder("sound_list_read");
    const toolkit::SAudioFile audioFile = ReadTestArchive(folder);
    REQUIRE(audioFile.vecSounds.size() == 3);
    CHECK(audioFile.vecSounds[0].has_value());
    CHECK_FALSE(audioFile.vecSounds[2].has_value());
    CHECK(audioFile.vecSoundErrors[2] == "sound block has an unknown version");
    CHECK(audioFile.vecMaterials.size() == 1);
    CHECK(toolkit::CollectSoundIds({&audioFile, 1}) == std::unordered_set<std::uint32_t>{100, 101, 102});
    CHECK(toolkit::CollectMaterialIds({&audioFile, 1}) == std::unordered_set<std::uint32_t>{7, 9});

    std::string strError;
    CHECK_FALSE(toolkit::ReadAudioFile(folder.Get() / "missing.tpa", strError));
    CHECK_FALSE(strError.empty());
}

TEST_CASE("the samples of a sound are read from the file when they are needed")
{
    const amber::tests::CTemporaryFolder folder("sound_list_samples");
    const toolkit::SAudioFile audioFile = ReadTestArchive(folder);
    std::string strError;
    const auto samples = toolkit::ReadSamples(audioFile, 0, strError);
    REQUIRE_MESSAGE(samples.has_value(), strError);
    CHECK(*samples == std::vector<std::int16_t>(4, 0x1111));
    CHECK_FALSE(toolkit::ReadSamples(audioFile, 2, strError));
    CHECK_FALSE(toolkit::ReadSamples(audioFile, 3, strError));

    REQUIRE(toolkit::WriteTextFile(audioFile.path, "shorter", strError));
    CHECK_FALSE(toolkit::ReadSamples(audioFile, 0, strError));
    CHECK(strError == "the file has changed since it was opened");
    std::filesystem::remove(audioFile.path);
    CHECK_FALSE(toolkit::ReadSamples(audioFile, 0, strError));
    CHECK(strError == "the file cannot be read");
}

TEST_CASE("subtitles that are longer than usual are read completely")
{
    const amber::tests::CTemporaryFolder folder("sound_list_long");
    const std::string strLong(5000, 'a');
    const auto path = folder.Get() / "Long.tpa";
    std::string strError;
    REQUIRE(
        toolkit::WriteWholeFile(path, audio::MakeArchive({audio::MakeBlock({.vecLines = {{1, strLong}}})}), strError));
    const auto audioFile = toolkit::ReadAudioFile(path, strError);
    REQUIRE_MESSAGE(audioFile.has_value(), strError);
    REQUIRE(audioFile->vecSounds[0].has_value());
    CHECK(audioFile->vecSounds[0]->vecLines[0].strText == strLong);
}

TEST_CASE("sound rows can be searched and sorted")
{
    const amber::tests::CTemporaryFolder folder("sound_list_rows");
    const toolkit::SAudioFile audioFile = ReadTestArchive(folder);
    const toolkit::SSoundNames names = MakeNames();
    std::vector<toolkit::SSoundRow> rows = toolkit::BuildSoundRows({&audioFile, 1}, &names);
    REQUIRE(rows.size() == 3);
    CHECK(rows[0].strName == "annecaution1");
    CHECK(rows[0].uUses == 1);
    CHECK(rows[0].uLines == 2);
    CHECK(rows[1].bCompressed);
    CHECK(rows[1].uChannels == 2);
    CHECK(rows[1].dSeconds == doctest::Approx(2049.0 / 22050.0));
    CHECK_FALSE(rows[2].bReadable);
    CHECK(toolkit::BuildSoundRows({&audioFile, 1}, nullptr)[0].strName.empty());

    CHECK(toolkit::FilterSoundRows(rows, "CORNERS") == std::vector<std::size_t>{0});
    CHECK(toolkit::FilterSoundRows(rows, "00000065") == std::vector<std::size_t>{1});
    CHECK(toolkit::FilterSoundRows(rows, "").size() == 3);

    toolkit::SortSoundRows(rows, toolkit::ESoundColumn::LENGTH, false);
    CHECK(Indexes(rows) == std::vector<std::size_t>{1, 0, 2});
    toolkit::SortSoundRows(rows, toolkit::ESoundColumn::NAME, true);
    CHECK(Indexes(rows) == std::vector<std::size_t>{0, 1, 2});
    toolkit::SortSoundRows(rows, toolkit::ESoundColumn::FORMAT, false);
    CHECK(rows[0].place.uIndex == 1);
}

TEST_CASE("a sound is described with its subtitles, uses and material pairs")
{
    const amber::tests::CTemporaryFolder folder("sound_list_details");
    toolkit::CSoundCollection sounds;
    sounds.Add(ReadTestArchive(folder));
    const toolkit::SSoundNames names = MakeNames();

    const toolkit::SEntryDetails voice = toolkit::DescribeSound(sounds, {0, 0}, &names);
    CHECK(Titles(voice) == std::vector<std::string>{"Sound", "Subtitles", "Used by"});
    CHECK(FieldValue(voice, "Name") == "annecaution1");
    CHECK(FieldValue(voice, "Archive") == "Test");
    CHECK(FieldValue(voice, "Format") == "22050 Hz mono 16 bit");
    CHECK(FieldValue(voice, "Line 2") == "Watch the corners");
    CHECK(FieldValue(voice, "Durations") == "12, 20");
    CHECK(FieldValue(voice, "jr") == "VocalAnne.A00");

    const toolkit::SEntryDetails contact = toolkit::DescribeSound(sounds, {0, 1}, &names);
    CHECK(Titles(contact) == std::vector<std::string>{"Sound", "Sound materials"});
    CHECK(FieldValue(contact, "Name") == "(no name)");
    CHECK(FieldValue(contact, "Format") == "22050 Hz stereo 16 bit ADPCM");
    REQUIRE(contact.vecTables.size() == 1);
    CHECK(contact.vecTables[0].vecCells == std::vector<std::string>{"metal soft", "00000009", "0"});

    const toolkit::SEntryDetails damaged = toolkit::DescribeSound(sounds, {0, 2}, nullptr);
    CHECK(FieldValue(damaged, "Name") == "(no name)");
    CHECK(damaged.strError == "sound block has an unknown version");
}
