/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_collection_test.cpp
 * Purpose: Tests of several audio archives together.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/audio_archive.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/files.hpp"
#include "toolkit/sound_collection.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace audio = amber::tests::audio;
namespace toolkit = amber::toolkit;

namespace
{

// An archive with uCount sounds, IDs 100, 101 and so on.
toolkit::SAudioFile ReadArchive(const amber::tests::CTemporaryFolder& folder, const std::string& strName,
                                std::size_t uCount)
{
    const auto path = folder.Get() / strName;
    const std::vector<std::vector<std::uint8_t>> vecBlocks(uCount, audio::MakeBlock({}));
    std::string strError;
    REQUIRE(toolkit::WriteWholeFile(path, audio::MakeArchive(vecBlocks), strError));
    auto archive = toolkit::ReadAudioFile(path, strError);
    REQUIRE_MESSAGE(archive.has_value(), strError);
    return std::move(*archive);
}

std::vector<toolkit::SSoundPlace> Places(const toolkit::CSoundCollection& sounds, std::uint32_t uSoundId)
{
    const auto places = sounds.Find(uSoundId);
    return {places.begin(), places.end()};
}

} // namespace

TEST_CASE("a sound is found in every archive that has it")
{
    const amber::tests::CTemporaryFolder folder("sound_collection_find");
    toolkit::CSoundCollection sounds;
    CHECK(sounds.IsEmpty());
    CHECK(sounds.Find(100).empty());
    CHECK(sounds.Add(ReadArchive(folder, "First.tpa", 1)) == 0);
    CHECK(sounds.Add(ReadArchive(folder, "Second.tpa", 2)) == 1);
    CHECK(sounds.GetSoundCount() == 3);

    CHECK(Places(sounds, 100) == std::vector<toolkit::SSoundPlace>{{0, 0}, {1, 0}});
    CHECK(Places(sounds, 101) == std::vector<toolkit::SSoundPlace>{{1, 1}});
    CHECK(sounds.Find(102).empty());
    CHECK(sounds.GetId({1, 1}) == 101);
    CHECK(sounds.GetSound({1, 1}).has_value());
    CHECK_FALSE(sounds.Contains({0, 1}));
    CHECK_FALSE(sounds.Contains({2, 0}));

    sounds.Clear();
    CHECK(sounds.IsEmpty());
    CHECK(sounds.Find(100).empty());
}

TEST_CASE("an archive opened again replaces the one of the same path")
{
    const amber::tests::CTemporaryFolder folder("sound_collection_replace");
    toolkit::CSoundCollection sounds;
    sounds.Add(ReadArchive(folder, "First.tpa", 2));
    sounds.Add(ReadArchive(folder, "Second.tpa", 1));
    CHECK(sounds.Add(ReadArchive(folder, "First.tpa", 1)) == 0);
    CHECK(sounds.GetArchives().size() == 2);
    CHECK(sounds.GetSoundCount() == 2);
    CHECK(sounds.Find(101).empty());
    CHECK(sounds.FindArchive(folder.Get() / "Second.tpa") == 1);
    CHECK_FALSE(sounds.FindArchive(folder.Get() / "Third.tpa"));
}

TEST_CASE("the rows of several archives can be told apart")
{
    const amber::tests::CTemporaryFolder folder("sound_collection_rows");
    toolkit::CSoundCollection sounds;
    sounds.Add(ReadArchive(folder, "Second.tpa", 2));
    sounds.Add(ReadArchive(folder, "First.tpa", 1));
    auto rows = toolkit::BuildSoundRows(sounds.GetArchives(), nullptr);
    REQUIRE(rows.size() == 3);
    CHECK(rows[0].strArchive == "Second");
    CHECK(rows[2].place == toolkit::SSoundPlace{1, 0});

    CHECK(toolkit::FilterSoundRows(rows, "", 0) == std::vector<std::size_t>{0, 1});
    CHECK(toolkit::FilterSoundRows(rows, "00000064", 1) == std::vector<std::size_t>{2});
    CHECK(toolkit::FilterSoundRows(rows, "00000064").size() == 2);

    toolkit::SortSoundRows(rows, toolkit::ESoundColumn::ARCHIVE, true);
    CHECK(rows[0].strArchive == "First");
    CHECK(rows[1].place == toolkit::SSoundPlace{0, 0});
}

TEST_CASE("the description of a sound names the other archives that have it")
{
    const amber::tests::CTemporaryFolder folder("sound_collection_details");
    toolkit::CSoundCollection sounds;
    sounds.Add(ReadArchive(folder, "First.tpa", 1));
    sounds.Add(ReadArchive(folder, "Second.tpa", 2));
    const auto FindSection = [](const toolkit::SEntryDetails& details)
    {
        return std::find_if(details.vecSections.begin(), details.vecSections.end(),
                            [](const toolkit::SEntrySection& section) { return section.strTitle == "Same ID"; });
    };

    const toolkit::SEntryDetails shared = toolkit::DescribeSound(sounds, {0, 0}, nullptr);
    const auto section = FindSection(shared);
    REQUIRE(section != shared.vecSections.end());
    REQUIRE(section->vecFields.size() == 1);
    CHECK(section->vecFields[0].strLabel == "Second");
    CHECK(section->vecFields[0].strValue == "position 0, 0.00 s, 22050 Hz mono 16 bit");

    const toolkit::SEntryDetails single = toolkit::DescribeSound(sounds, {1, 1}, nullptr);
    CHECK(FindSection(single) == single.vecSections.end());
}

TEST_CASE("an archive that is taken out leaves the others searchable")
{
    const amber::tests::CTemporaryFolder folder("sound_collection_remove");
    toolkit::CSoundCollection sounds;
    sounds.Add(ReadArchive(folder, "First.tpa", 2));
    sounds.Add(ReadArchive(folder, "Second.tpa", 1));
    CHECK_FALSE(sounds.Remove(folder.Get() / "Third.tpa"));
    CHECK(sounds.Remove(folder.Get() / "First.tpa"));
    CHECK(Places(sounds, 100) == std::vector<toolkit::SSoundPlace>{{0, 0}});
    CHECK(sounds.Find(101).empty());
}

TEST_CASE("the archives of a level are those beside it or those of the list")
{
    const amber::tests::CTemporaryFolder folder("sound_collection_level");
    std::string strError;
    for (const char* szName : {"Second.TPA", "first.tpa", "level.grf"})
    {
        REQUIRE(toolkit::WriteTextFile(folder.Get() / szName, "x", strError));
    }
    const auto level = folder.Get() / "level.grf";
    CHECK(toolkit::FindLevelArchives(level, {}) ==
          std::vector<std::filesystem::path>{folder.Get() / "first.tpa", folder.Get() / "Second.TPA"});
    const std::vector<std::string> vecList = {"other/Listed.tpa"};
    CHECK(toolkit::FindLevelArchives(level, vecList) ==
          std::vector<std::filesystem::path>{std::filesystem::path("other") / "Listed.tpa"});
}

TEST_CASE("another level closes the archives of the last one but not those of the user")
{
    const amber::tests::CTemporaryFolder folder("sound_collection_change");
    toolkit::CSoundCollection sounds;
    for (const char* szName : {"Level.tpa", "Both.tpa", "User.tpa"})
    {
        sounds.Add(ReadArchive(folder, szName, 1));
    }
    const std::vector<std::filesystem::path> vecLoaded = {folder.Get() / "Level.tpa", folder.Get() / "Both.tpa"};
    // The new one stands in the list twice.
    const std::vector<std::filesystem::path> vecWanted = {folder.Get() / "Both.tpa", folder.Get() / "New.tpa",
                                                          folder.Get() / "New.tpa"};
    const toolkit::SArchiveChange change = toolkit::ChangeArchives(sounds, vecLoaded, vecWanted);
    CHECK(change.vecClose == std::vector<std::filesystem::path>{folder.Get() / "Level.tpa"});
    CHECK(change.vecLoad == std::vector<std::filesystem::path>{folder.Get() / "New.tpa"});
}
