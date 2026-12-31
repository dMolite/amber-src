/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_sounds_test.cpp
 * Purpose: Tests of the sounds of a level with a loopback device and archives
 *          of their own.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/audio_device.hpp"
#include "engine/level_sounds.hpp"
#include "formats/audio.hpp"
#include "support/audio_archive.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace audio = amber::tests::audio;
namespace toolkit = amber::toolkit;

namespace
{

constexpr std::uint32_t SAMPLE_RATE = 48000;

// An archive with one sound of this name, by default a short one.
void WriteArchive(const amber::tests::CTemporaryFolder& folder, const std::string& strFile, const std::string& strSound,
                  std::uint32_t uSeconds = 0, std::vector<std::pair<std::uint32_t, std::string>> vecLines = {})
{
    audio::SBlockSpec spec;
    spec.vecLines = std::move(vecLines);
    if (uSeconds > 0)
    {
        spec.uStoredSize = spec.uSampleRate * 2 * uSeconds;
        spec.uUnpackedSize = spec.uStoredSize;
    }
    std::vector<std::uint8_t> vecData = audio::MakeArchive({audio::MakeBlock(spec)});
    const std::uint32_t uId = amber::formats::SoundNameId(strSound);
    for (std::size_t i = 0; i < 4; ++i)
    {
        vecData[audio::HEADER + i] = static_cast<std::uint8_t>(uId >> (8 * i));
    }
    std::string strError;
    REQUIRE(toolkit::WriteWholeFile(folder.Get() / strFile, vecData, strError));
}

void WaitUntilLoaded(amber::CLevelSounds& sounds)
{
    for (int i = 0; i < 1000 && sounds.IsLoading(); ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        sounds.Update();
    }
    REQUIRE_FALSE(sounds.IsLoading());
}

std::string LevelIn(const amber::tests::CTemporaryFolder& folder)
{
    return toolkit::PathToUtf8(folder.Get() / "level.grf");
}

} // namespace

TEST_CASE("CLevelSounds plays the sounds of the archives beside the level")
{
    const amber::tests::CTemporaryFolder folder("level_sounds_play");
    WriteArchive(folder, "First.tpa", "Hello");
    WriteArchive(folder, "Second.tpa", "Other");
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CLevelSounds sounds(device);
    sounds.Open(LevelIn(folder));
    CHECK(sounds.IsLoading());
    CHECK_FALSE(sounds.Play("Hello"));
    WaitUntilLoaded(sounds);
    CHECK(sounds.GetSounds().GetSoundCount() == 2);

    // The case does not matter, and sounds play side by side.
    CHECK(sounds.Play("HELLO"));
    CHECK(sounds.Play("other", {.position = amber::SVector3{1.0F, 2.0F, 3.0F}}));
    CHECK_FALSE(sounds.Play("missing"));
    CHECK(sounds.GetPlayingCount() == 2);
    sounds.Update();
    CHECK(sounds.GetPlayingCount() == 2);
    // Both are over after a second.
    device.Render(SAMPLE_RATE);
    sounds.Update();
    CHECK(sounds.GetPlayingCount() == 0);

    CHECK(sounds.Play("Hello"));
    sounds.StopAll();
    CHECK(sounds.GetPlayingCount() == 0);
    CHECK(sounds.PlayById(amber::formats::SoundNameId("hello")));
    CHECK_FALSE(sounds.PlayById(1));
}

TEST_CASE("CLevelSounds looks only in the wanted archive")
{
    const amber::tests::CTemporaryFolder folder("level_sounds_archive");
    WriteArchive(folder, "First.tpa", "Hello");
    WriteArchive(folder, "Second.tpa", "Hello", 2);
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CLevelSounds sounds(device);
    sounds.Open(LevelIn(folder));
    WaitUntilLoaded(sounds);

    // The one of the second archive is longer.
    const auto PlaysLong = [&](std::string_view strArchive)
    {
        REQUIRE(sounds.Play("Hello", {.strArchive = strArchive}));
        device.Render(SAMPLE_RATE * 3 / 2);
        sounds.Update();
        const bool bPlaying = sounds.GetPlayingCount() == 1;
        sounds.StopAll();
        return bPlaying;
    };
    CHECK_FALSE(PlaysLong(""));
    CHECK_FALSE(PlaysLong("first"));
    CHECK(PlaysLong("second"));
    CHECK_FALSE(sounds.Play("Hello", {.strArchive = "missing"}));
}

TEST_CASE("CLevelSounds loops, fades and stops single sounds")
{
    const amber::tests::CTemporaryFolder folder("level_sounds_single");
    WriteArchive(folder, "First.tpa", "Hello");
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CLevelSounds sounds(device);
    sounds.Open(LevelIn(folder));
    WaitUntilLoaded(sounds);

    const auto uLooped = sounds.Play("Hello", {.position = {}, .flVolume = 0.0F, .bLooped = true});
    const auto uOnce = sounds.Play("Hello");
    REQUIRE(uLooped != 0);
    REQUIRE(uOnce != 0);
    CHECK(uLooped != uOnce);
    device.Render(SAMPLE_RATE);
    CHECK(sounds.IsPlaying(uLooped));
    CHECK_FALSE(sounds.IsPlaying(uOnce));
    const auto isLoud = [](std::int16_t nSample) { return nSample > 100; };
    CHECK(std::ranges::none_of(device.Render(SAMPLE_RATE), isLoud));
    sounds.SetVolume(uLooped, 1.0F);
    CHECK(std::ranges::any_of(device.Render(SAMPLE_RATE), isLoud));

    sounds.Update();
    sounds.Stop(uOnce);
    CHECK(sounds.GetPlayingCount() == 1);
    sounds.Stop(uLooped);
    CHECK(sounds.GetPlayingCount() == 0);
    CHECK_FALSE(sounds.IsPlaying(uLooped));
}

TEST_CASE("CLevelSounds shows the lines of its sounds one after the other")
{
    const amber::tests::CTemporaryFolder folder("level_sounds_subtitles");
    WriteArchive(folder, "First.tpa", "Long", 2, {{10, "One\rmore"}, {10, "Tw\xF6"}});
    WriteArchive(folder, "Second.tpa", "Next", 0, {{5, "Three"}});
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CLevelSounds sounds(device);
    sounds.Open(LevelIn(folder));
    WaitUntilLoaded(sounds);
    sounds.UpdateSubtitles(1.0);
    CHECK(sounds.GetSubtitle().empty());

    auto uLong = sounds.Play("Long");
    sounds.UpdateSubtitles(0.0);
    CHECK(sounds.GetSubtitle() == "One\nmore");
    REQUIRE(sounds.Play("Next"));
    sounds.UpdateSubtitles(2.1);
    CHECK(sounds.GetSubtitle() == "Tw\xC3\xB6");
    // The lines stay when their sounds are over.
    device.Render(SAMPLE_RATE * 3);
    sounds.Update();
    CHECK(sounds.GetPlayingCount() == 0);
    sounds.Stop(uLong);
    sounds.UpdateSubtitles(1.0);
    CHECK(sounds.GetSubtitle() == "Tw\xC3\xB6");
    sounds.UpdateSubtitles(1.0);
    CHECK(sounds.GetSubtitle() == "Three");
    sounds.UpdateSubtitles(1.0);
    CHECK(sounds.GetSubtitle().empty());

    // Those of a stopped sound go.
    uLong = sounds.Play("Long");
    REQUIRE(sounds.Play("Next"));
    sounds.UpdateSubtitles(0.1);
    sounds.Stop(uLong);
    CHECK(sounds.GetSubtitle().empty());
    sounds.UpdateSubtitles(0.1);
    CHECK(sounds.GetSubtitle() == "Three");
    sounds.StopAll();
    CHECK(sounds.GetSubtitle().empty());
}

TEST_CASE("CLevelSounds keeps the archives of the same folder and closes others")
{
    const amber::tests::CTemporaryFolder folder("level_sounds_first");
    WriteArchive(folder, "First.tpa", "Hello");
    const amber::tests::CTemporaryFolder other("level_sounds_second");
    WriteArchive(other, "Second.tpa", "Other");
    amber::CAudioDevice device;
    REQUIRE(device.OpenLoopback(SAMPLE_RATE));
    amber::CLevelSounds sounds(device);
    sounds.Open(LevelIn(folder));
    WaitUntilLoaded(sounds);
    REQUIRE(sounds.Play("Hello"));

    // The next level stops what plays.
    sounds.Open(LevelIn(folder));
    CHECK_FALSE(sounds.IsLoading());
    CHECK(sounds.GetPlayingCount() == 0);
    CHECK(sounds.Play("Hello"));

    // The second one replaces the first, also when it opens during the loading.
    sounds.Open(LevelIn(other));
    sounds.Open(LevelIn(other));
    WaitUntilLoaded(sounds);
    CHECK(sounds.Play("Other"));
    CHECK_FALSE(sounds.Play("Hello"));
}

TEST_CASE("CLevelSounds stays silent without an output or a damaged archive")
{
    const amber::tests::CTemporaryFolder folder("level_sounds_silent");
    WriteArchive(folder, "Good.tpa", "Hello");
    std::string strError;
    REQUIRE(toolkit::WriteTextFile(folder.Get() / "Bad.tpa", "no archive", strError));
    amber::CAudioDevice device;
    amber::CLevelSounds sounds(device);
    sounds.Open(LevelIn(folder));
    WaitUntilLoaded(sounds);
    CHECK(sounds.GetSounds().GetSoundCount() == 1);
    CHECK_FALSE(sounds.Play("Hello"));
}
