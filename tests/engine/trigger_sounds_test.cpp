/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_sounds_test.cpp
 * Purpose: Tests of playing the sounds of triggers with a loopback device, an
 *          archive and a level of their own.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/trigger_sounds.hpp"

#include "audio/audio_device.hpp"
#include "formats/audio.hpp"
#include "support/audio_archive.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace audio = amber::tests::audio;
namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

constexpr std::uint32_t SAMPLE_RATE = 48000;
constexpr amber::SVector3 CENTER{0.0F, 0.0F, 0.0F};
constexpr amber::SVector3 OUTSIDE{20.0F, 0.0F, 0.0F};
constexpr float RADIUS = 10.0F;
// Both bytes of the samples of the sounds One and Two; Quiet has half of it.
constexpr std::uint8_t LEVEL = 0x10;

using Content = decltype(formats::SValue::content);
using Properties = std::vector<std::pair<std::string, Content>>;

// Adds the values to the table and returns their numbers.
formats::ValueGroup AddValues(formats::SValueTable& table, const Properties& properties)
{
    formats::ValueGroup group;
    for (const auto& [strName, content] : properties)
    {
        table.vecStrings.push_back({strName, 1});
        group.push_back(static_cast<std::uint32_t>(table.vecValues.size()));
        table.vecValues.push_back({static_cast<std::uint32_t>(table.vecStrings.size() - 1), 0, content});
    }
    return group;
}

// A level with one trigger at 0 and an object named Horn beside it.
class CTriggerFixture
{
public:
    // The groups Action00 and so on, in the wrong order as in the files.
    explicit CTriggerFixture(const std::vector<Properties>& vecActions)
    {
        std::vector<std::uint8_t> vecData =
            audio::MakeArchive({MakeSecond(LEVEL), MakeSecond(LEVEL), MakeSecond(LEVEL / 2)});
        SetId(vecData, 0, "One");
        SetId(vecData, 1, "Two");
        SetId(vecData, 2, "Quiet");
        std::string strError;
        for (const char* pArchive : {"ambient.tpa", "Effects.tpa", "Stream.tpa"})
        {
            REQUIRE(toolkit::WriteWholeFile(m_folder.Get() / pArchive, vecData, strError));
        }
        REQUIRE(m_device.OpenLoopback(SAMPLE_RATE));
        m_device.SetListener(CENTER, {0.0F, 1.0F, 0.0F});
        m_sounds.Open(toolkit::PathToUtf8(m_folder.Get() / "level.grf"));
        for (int i = 0; i < 1000 && m_sounds.IsLoading(); ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            m_sounds.Update();
        }
        REQUIRE_FALSE(m_sounds.IsLoading());

        formats::SValueTable& table = m_structure.table;
        AddValues(table, {{"unused", false}});
        Properties groups;
        for (std::size_t i = vecActions.size(); i-- > 0;)
        {
            groups.emplace_back("Action0" + std::to_string(i), AddValues(table, vecActions[i]));
        }
        const formats::ValueGroup set = AddValues(table, {{"Set", AddValues(table, groups)}});
        toolkit::SLevelPlacement trigger;
        trigger.strClass = "CLocationTrigger";
        trigger.placement.uPropertySet = set[0];
        trigger.placement.position = CENTER;
        toolkit::SLevelPlacement horn;
        horn.strName = "Horn";
        horn.bNamed = true;
        horn.placement.position = {-3.0F, 0.0F, 0.0F};
        m_structure.vecPlacements = {trigger, horn};
        m_triggers = toolkit::ReadLevelTriggers(m_structure);
    }

    bool Play(std::size_t uPlacement = 0)
    {
        return m_player.Play(m_structure, m_triggers, uPlacement, &m_volume);
    }

    // The same trigger once more; returns its placement.
    std::size_t AddCopy()
    {
        m_structure.vecPlacements.push_back(m_structure.vecPlacements[0]);
        m_triggers = toolkit::ReadLevelTriggers(m_structure);
        return m_structure.vecPlacements.size() - 1;
    }

    void Fire(std::size_t uPlacement = 0)
    {
        m_player.Fire(m_structure, m_triggers, uPlacement, &m_volume);
    }

    // The loudest sample of each side after so many seconds in small steps.
    std::pair<int, int> Hear(double dSeconds, const amber::SVector3& listener = CENTER)
    {
        constexpr double STEP = 0.05;
        std::pair<int, int> peaks(0, 0);
        for (double dTime = 0.0; dTime < dSeconds - (STEP / 2.0); dTime += STEP)
        {
            m_sounds.Update();
            m_player.Update(listener, STEP);
            const std::vector<std::int16_t> vecSamples = m_device.Render(static_cast<std::size_t>(SAMPLE_RATE * STEP));
            peaks = {0, 0};
            for (std::size_t i = 0; i + 1 < vecSamples.size(); i += 2)
            {
                peaks.first = std::max(peaks.first, std::abs(static_cast<int>(vecSamples[i])));
                peaks.second = std::max(peaks.second, std::abs(static_cast<int>(vecSamples[i + 1])));
            }
        }
        return peaks;
    }

    amber::tests::CTemporaryFolder m_folder{"trigger_sounds"};
    amber::CAudioDevice m_device;
    amber::CLevelSounds m_sounds{m_device};
    amber::CTriggerSounds m_player{m_sounds};
    toolkit::SLevelStructure m_structure;
    toolkit::SLevelTriggers m_triggers;
    amber::STriggerVolume m_volume{.flScale = RADIUS};

private:
    // One second of a constant level.
    static std::vector<std::uint8_t> MakeSecond(std::uint8_t uLevel)
    {
        constexpr std::uint32_t RATE = 22050;
        return audio::MakeBlock({.uSampleRate = RATE,
                                 .uStoredSize = RATE * 2,
                                 .uUnpackedSize = RATE * 2,
                                 .vecSoundData = std::vector<std::uint8_t>(RATE * std::size_t{2}, uLevel)});
    }

    static void SetId(std::vector<std::uint8_t>& vecData, std::size_t uEntry, const std::string& strName)
    {
        amber::tests::SetU32(vecData, audio::HEADER + (uEntry * audio::ENTRY), formats::SoundNameId(strName));
    }
};

Properties Speech(const std::string& strSound)
{
    return {{"ActionType", std::int32_t{0}}, {"Sample", strSound}};
}

Properties Music(const std::string& strSound)
{
    return {{"ActionType", std::int32_t{2}}, {"Sample", strSound}};
}

} // namespace

TEST_CASE("an ambient sound is full in the middle and silent from the edge on")
{
    CHECK(amber::GetAmbientVolume(0.0F, 0.8F) == 1.0F);
    CHECK(amber::GetAmbientVolume(0.8F, 0.8F) == 1.0F);
    // 40 dB from there to the edge.
    CHECK(amber::GetAmbientVolume(0.9F, 0.8F) == doctest::Approx(0.1F));
    CHECK(amber::GetAmbientVolume(0.999F, 0.8F) == doctest::Approx(0.01F).epsilon(0.05));
    CHECK(amber::GetAmbientVolume(1.0F, 0.8F) == 0.0F);
    CHECK(amber::GetAmbientVolume(5.0F, 0.8F) == 0.0F);
    // Values that no level has.
    CHECK(amber::GetAmbientVolume(0.99F, 1.0F) == 1.0F);
    CHECK(amber::GetAmbientVolume(1.0F, 2.0F) == 0.0F);
}

TEST_CASE("a looped ambient sound follows the listener until it is stopped")
{
    CTriggerFixture fixture({{{"ActionType", std::int32_t{1}},
                              {"Sample", std::string("One")},
                              {"Looped", true},
                              {"MaxVolDistance", 0.5F}}});
    REQUIRE(fixture.Play());
    CHECK(fixture.m_player.IsPlaying(0));
    const auto middle = fixture.Hear(0.5);
    CHECK(middle.first > 1000);
    CHECK(middle.first == middle.second);
    CHECK(fixture.m_player.GetVolume(0) == 1.0F);

    const auto edge = fixture.Hear(0.5, {7.5F, 0.0F, 0.0F});
    CHECK(edge.first == doctest::Approx(middle.first / 10.0).epsilon(0.02));
    CHECK(edge.first == edge.second);
    // It goes on outside, unheard.
    CHECK(fixture.Hear(2.0, OUTSIDE).first <= 1);
    CHECK(fixture.m_player.GetVolume(0) == 0.0F);
    CHECK(fixture.Hear(0.5).first == doctest::Approx(middle.first).epsilon(0.02));

    fixture.m_player.Stop(0);
    CHECK_FALSE(fixture.m_player.IsPlaying(0));
    CHECK(fixture.m_sounds.GetPlayingCount() == 0);
}

TEST_CASE("a sequence of ambient sounds goes on after its pause")
{
    CTriggerFixture fixture({{{"ActionType", std::int32_t{1}},
                              {"A00", std::string("One")},
                              {"A01", std::string("missing")},
                              {"SequenceDelayMin", 1.0F},
                              {"SequenceDelayMax", 1.0F}}});
    REQUIRE(fixture.Play());
    CHECK(fixture.Hear(0.5).first > 1000);
    CHECK(fixture.Hear(1.0).first <= 1);
    CHECK(fixture.Hear(1.0).first > 1000);
    CHECK(fixture.m_player.IsPlaying(0));
}

TEST_CASE("the lines of a conversation wait for each other and are loud everywhere")
{
    CTriggerFixture fixture(
        {Speech("One"), Speech("Two"), {{"ActionType", std::int32_t{25}}, {"Delay", 3.0F}}, Speech("One")});
    REQUIRE(fixture.Play());
    CHECK(fixture.Hear(0.5, OUTSIDE).first > 1000);
    CHECK(fixture.m_sounds.GetPlayingCount() == 1);
    CHECK_FALSE(fixture.m_player.GetVolume(0));
    CHECK(fixture.Hear(1.0, OUTSIDE).first > 1000);
    CHECK(fixture.m_sounds.GetPlayingCount() == 1);
    // The third waits 3 seconds from the start, not from the second line.
    CHECK(fixture.Hear(1.0, OUTSIDE).first <= 1);
    CHECK(fixture.Hear(1.0, OUTSIDE).first > 1000);
    fixture.Hear(1.0, OUTSIDE);
    CHECK_FALSE(fixture.m_player.IsPlaying(0));
}

TEST_CASE("a sound at an object comes from there")
{
    CTriggerFixture fixture(
        {{{"ActionType", std::int32_t{23}}, {"Sample", std::string("One")}, {"Emitter", std::string("horn")}}});
    REQUIRE(fixture.Play());
    const auto peaks = fixture.Hear(0.5);
    CHECK(peaks.first > 2 * peaks.second);
}

TEST_CASE("the attenuation of a sound at an object says how far it is heard")
{
    const auto HearFar = [](float flAttenuation)
    {
        CTriggerFixture fixture(
            {{{"ActionType", std::int32_t{23}}, {"Sample", std::string("One")}, {"Attenuation", flAttenuation}}});
        REQUIRE(fixture.Play());
        // The listener of the device, not the one that moves for ambient sounds.
        fixture.m_device.SetListener({0.0F, -30.0F, 0.0F}, {0.0F, 1.0F, 0.0F});
        return fixture.Hear(0.5).first;
    };
    // 3 / (attenuation * 30)
    const int iFull = HearFar(0.0F);
    CHECK(iFull > 1000);
    CHECK(HearFar(1.0F) == doctest::Approx(iFull / 10.0).epsilon(0.05));
    CHECK(HearFar(2.0F) == doctest::Approx(iFull / 20.0).epsilon(0.05));
}

TEST_CASE("a looped ambient sound without MaxVolDistance is full up to the edge")
{
    CTriggerFixture fixture({{{"ActionType", std::int32_t{1}}, {"Sample", std::string("One")}, {"Looped", true}}});
    REQUIRE(fixture.Play());
    const int iMiddle = fixture.Hear(0.5).first;
    CHECK(iMiddle > 1000);
    CHECK(fixture.Hear(0.5, {9.9F, 0.0F, 0.0F}).first == doctest::Approx(iMiddle).epsilon(0.02));
    CHECK(fixture.Hear(0.5, OUTSIDE).first <= 1);
}

TEST_CASE("the volumes of speech and ambient sounds are decibels")
{
    const auto HearAction = [](const Properties& properties)
    {
        CTriggerFixture fixture({properties});
        REQUIRE(fixture.Play());
        return fixture.Hear(0.5).first;
    };
    const auto Ambient = [](float flMin, float flMax)
    {
        return Properties{{"ActionType", std::int32_t{1}},
                          {"Sample", std::string("One")},
                          {"MasterVolumeMin", flMin},
                          {"MasterVolumeMax", flMax}};
    };
    const int iFull = HearAction(Speech("One"));
    CHECK(HearAction({{"ActionType", std::int32_t{0}}, {"Sample", std::string("One")}, {"Volume", -20.0F}}) ==
          doctest::Approx(iFull / 10.0).epsilon(0.02));
    CHECK(HearAction(Ambient(-20.0F, -20.0F)) == doctest::Approx(iFull / 10.0).epsilon(0.02));
    const int iBetween = HearAction(Ambient(-20.0F, -6.0F));
    CHECK(iBetween > iFull / 11);
    CHECK(iBetween < iFull * 0.52);
    // Only ambient sounds have a MasterVolume.
    CHECK(HearAction({{"ActionType", std::int32_t{0}},
                      {"Sample", std::string("One")},
                      {"MasterVolumeMin", -20.0F},
                      {"MasterVolumeMax", -20.0F}}) == doctest::Approx(iFull).epsilon(0.02));
}

TEST_CASE("actions with the same name keep their own sounds")
{
    CTriggerFixture fixture({Speech("One"), Speech("Two")});
    // As in three triggers of the game.
    for (formats::STableString& name : fixture.m_structure.table.vecStrings)
    {
        if (name.strText == "Action01")
        {
            name.strText = "Action00";
        }
    }
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(fixture.m_structure);
    const std::vector<toolkit::SSoundAction> vecActions =
        toolkit::FindSoundActions(fixture.m_structure.table, triggers.vecTriggers.at(0));
    REQUIRE(vecActions.size() == 2);
    CHECK(vecActions[0].vecSounds.size() == 1);
    CHECK(vecActions[1].vecSounds.size() == 1);
    CHECK(vecActions[0].vecSounds != vecActions[1].vecSounds);
}

TEST_CASE("triggers without sounds, sounds that are missing and playing again")
{
    CTriggerFixture silent({{{"ActionType", std::int32_t{22}}, {"Sample", std::string("One")}}});
    CHECK_FALSE(silent.Play());
    CHECK_FALSE(silent.m_player.Play(silent.m_structure, silent.m_triggers, 1, nullptr));

    CTriggerFixture missing({Speech("missing")});
    CHECK(missing.Play());
    missing.Hear(0.1);
    CHECK_FALSE(missing.m_player.IsPlaying(0));

    CTriggerFixture twice({Speech("One")});
    REQUIRE(twice.Play());
    twice.Hear(0.5);
    REQUIRE(twice.Play());
    twice.Hear(0.1);
    CHECK(twice.m_sounds.GetPlayingCount() == 1);
    twice.m_player.StopAll();
    CHECK(twice.m_sounds.GetPlayingCount() == 0);
    CHECK_FALSE(twice.m_player.IsPlaying(0));
}

TEST_CASE("an ambient sound that goes on by itself does not start over when its trigger fires again")
{
    CTriggerFixture ambient({{{"ActionType", std::int32_t{1}}, {"Sample", std::string("One")}, {"Looped", true}}});
    ambient.Fire();
    ambient.Hear(0.1);
    const std::size_t uPlaying = ambient.m_sounds.GetPlayingCount();
    CHECK(uPlaying == 1);
    ambient.Fire();
    // Started over, it would wait for the next step.
    CHECK(ambient.m_sounds.GetPlayingCount() == 1);
}

TEST_CASE("a trigger that fires again starts its speech over")
{
    CTriggerFixture speech({Speech("One")});
    speech.Fire();
    speech.Hear(0.8);
    speech.Fire();
    CHECK(speech.Hear(0.8).first > 1000);
    CHECK(speech.m_sounds.GetPlayingCount() == 1);
}

TEST_CASE("a trigger without sounds fires unheard")
{
    CTriggerFixture silent({{{"ActionType", std::int32_t{22}}}});
    silent.Fire();
    silent.m_player.Fire(silent.m_structure, silent.m_triggers, 1, nullptr);
    CHECK_FALSE(silent.m_player.IsPlaying(0));
    CHECK_FALSE(silent.m_player.IsPlaying(1));
}

TEST_CASE("music that fires while other music plays is left out")
{
    CTriggerFixture fixture({Music("One")});
    const std::size_t uSecond = fixture.AddCopy();
    fixture.Fire();
    fixture.Hear(0.2);
    REQUIRE(fixture.m_sounds.GetPlayingCount() == 1);
    fixture.Fire(uSecond);
    fixture.Hear(0.2);
    CHECK(fixture.m_player.IsPlaying(0));
    CHECK_FALSE(fixture.m_player.IsPlaying(uSecond));
    // It does not follow later.
    fixture.Hear(1.0);
    CHECK(fixture.m_sounds.GetPlayingCount() == 0);
    fixture.Fire(uSecond);
    CHECK(fixture.Hear(0.2).first > 1000);
}

TEST_CASE("music played on request ends the music before it")
{
    CTriggerFixture fixture({Music("One")});
    const std::size_t uSecond = fixture.AddCopy();
    fixture.Fire();
    fixture.Hear(0.2);
    REQUIRE(fixture.Play(uSecond));
    fixture.Hear(0.2);
    CHECK(fixture.m_sounds.GetPlayingCount() == 1);
    CHECK_FALSE(fixture.m_player.IsPlaying(0));
    CHECK(fixture.m_player.IsPlaying(uSecond));
}

TEST_CASE("the speech of a trigger waits for that of the triggers before it")
{
    CTriggerFixture fixture({Speech("One"), Speech("Two")});
    const std::size_t uSecond = fixture.AddCopy();
    fixture.Fire();
    fixture.Hear(0.2);
    fixture.Fire(uSecond);
    // Both lines of the first trigger come before it.
    for (int i = 0; i < 3; ++i)
    {
        fixture.Hear(0.5);
        CHECK(fixture.m_sounds.GetPlayingCount() == 1);
        CHECK(fixture.m_player.IsPlaying(0));
    }
    fixture.Hear(1.0);
    CHECK_FALSE(fixture.m_player.IsPlaying(0));
    CHECK(fixture.m_player.IsPlaying(uSecond));
    CHECK(fixture.m_sounds.GetPlayingCount() == 1);
}

TEST_CASE("speech played on request does not wait for the level")
{
    CTriggerFixture fixture({Speech("One")});
    const std::size_t uSecond = fixture.AddCopy();
    fixture.Fire();
    fixture.Hear(0.2);
    REQUIRE(fixture.Play(uSecond));
    fixture.Hear(0.1);
    CHECK(fixture.m_sounds.GetPlayingCount() == 2);
}

TEST_CASE("there is a short pause between two lines of speech")
{
    CTriggerFixture fixture({Speech("One"), Speech("Two")});
    fixture.Fire();
    CHECK(fixture.Hear(0.9).first > 1000);
    CHECK(fixture.Hear(0.2).first <= 1);
    CHECK(fixture.Hear(0.2).first > 1000);
}

TEST_CASE("an ambient sound that plays once ends at the edge")
{
    CTriggerFixture fixture({{{"ActionType", std::int32_t{1}}, {"Sample", std::string("One")}}});
    SUBCASE("as in the game")
    {
        fixture.Fire();
        CHECK(fixture.Hear(0.3, {9.9F, 0.0F, 0.0F}).first > 1000);
        CHECK(fixture.Hear(0.1, OUTSIDE).first <= 1);
        // For good, also for a player who comes back at once.
        CHECK(fixture.Hear(0.1).first <= 1);
        CHECK_FALSE(fixture.m_player.IsPlaying(0));
    }
    SUBCASE("or goes on")
    {
        fixture.m_player.SetOriginalCutoff(false);
        fixture.Fire();
        fixture.Hear(0.3);
        CHECK(fixture.Hear(0.3, OUTSIDE).first > 1000);
    }
    SUBCASE("but not before the listener was inside")
    {
        fixture.Fire();
        CHECK(fixture.Hear(0.3, OUTSIDE).first > 1000);
    }
}

TEST_CASE("the ProcessStyle says whether a sequence keeps its order")
{
    const auto Find = [](std::int32_t iStyle)
    {
        // In the wrong order, as in the files.
        CTriggerFixture fixture({{{"ActionType", std::int32_t{1}},
                                  {"ProcessStyle", iStyle},
                                  {"A01", std::string("Two")},
                                  {"A02", std::string("missing")},
                                  {"A00", std::string("One")}}});
        return toolkit::FindSoundActions(fixture.m_structure.table, fixture.m_triggers.vecTriggers.at(0)).at(0);
    };
    CHECK(Find(5).bInOrder);
    CHECK(Find(5).vecSounds == std::vector<std::string>{"One", "Two", "missing"});
    CHECK_FALSE(Find(6).bInOrder);
}

TEST_CASE("a sequence in order starts over at its end")
{
    CTriggerFixture fixture({{{"ActionType", std::int32_t{1}},
                              {"ProcessStyle", std::int32_t{5}},
                              {"A02", std::string("Quiet")},
                              {"A01", std::string("missing")},
                              {"A00", std::string("One")}}});
    fixture.Fire();
    std::vector<int> vecPeaks;
    for (int i = 0; i < 4; ++i)
    {
        vecPeaks.push_back(fixture.Hear(0.5).first);
        fixture.Hear(0.55);
    }
    CHECK(vecPeaks[0] > 1000);
    CHECK(vecPeaks[1] == doctest::Approx(vecPeaks[0] / 2.0).epsilon(0.02));
    CHECK(vecPeaks[2] == vecPeaks[0]);
    CHECK(vecPeaks[3] == vecPeaks[1]);
}
