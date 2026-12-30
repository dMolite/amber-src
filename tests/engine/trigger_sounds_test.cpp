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

#include "support/trigger_fixture.hpp"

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

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

using amber::tests::CENTER;
using amber::tests::CTriggerFixture;
using amber::tests::Music;
using amber::tests::OUTSIDE;
using amber::tests::Properties;
using amber::tests::Speech;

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

TEST_CASE("the reverb of a trigger is read from its action")
{
    const auto Find = [](const Properties& properties)
    {
        const CTriggerFixture fixture({Speech("One"), properties});
        return toolkit::FindReverbAction(fixture.m_structure.table, fixture.m_triggers.vecTriggers.at(0));
    };
    CHECK_FALSE(Find(Speech("Two")).has_value());
    const auto all = Find({{"ActionType", std::int32_t{29}},
                           {"ReverbDamping", 0.03F},
                           {"ReverbDecay", 10.05F},
                           {"ReverbVolume", 0.5F},
                           {"AudioEnvironment", std::int32_t{10}}});
    REQUIRE(all.has_value());
    CHECK(all->iEnvironment == 10);
    CHECK(all->flVolume == 0.5F);
    CHECK(all->flDecay == 10.05F);
    CHECK(all->flDamping == 0.03F);
    // As in the level as2, whose volume has another name.
    const auto unnamed = Find({{"ActionType", std::int32_t{29}}, {"Reverb", 0.45F}});
    REQUIRE(unnamed.has_value());
    CHECK_FALSE(unnamed->flVolume.has_value());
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
