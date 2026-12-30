/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_list_test.cpp
 * Purpose: Tests of the list of what plays in a level and what waits.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/sound_list.hpp"

#include "support/trigger_fixture.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

using amber::GetSoundRows;
using amber::SSoundRow;
using amber::tests::CTriggerFixture;
using amber::tests::Music;
using amber::tests::OUTSIDE;
using amber::tests::Speech;

TEST_CASE("the list shows the queue of the speech")
{
    CTriggerFixture fixture({Speech("One"), Speech("Two")});
    CHECK(GetSoundRows(fixture.m_sounds, fixture.m_player).empty());
    const std::size_t uSecond = fixture.AddCopy();
    fixture.Fire();
    fixture.Fire(uSecond);
    fixture.Hear(0.2);
    const std::vector<SSoundRow> vecRows = GetSoundRows(fixture.m_sounds, fixture.m_player);
    REQUIRE(vecRows.size() == 4);
    CHECK(vecRows[0].szKind == std::string("Speech"));
    CHECK(vecRows[0].strSound == "One");
    CHECK(vecRows[0].uSound != 0);
    CHECK(vecRows[0].strTime == "0.2 / 1.0 s");
    CHECK(vecRows[0].strLevel == "0 dB");
    CHECK(vecRows[1].strSound == "Two");
    CHECK(vecRows[1].uSound == 0);
    CHECK(vecRows[1].strTime == "after 1 line");
    CHECK(vecRows[1].strLevel.empty());
    CHECK(vecRows[1].placement == 0);
    CHECK(vecRows[3].placement == uSecond);
    CHECK(vecRows[3].strTime == "after 3 lines");
}

TEST_CASE("the list shows how loud sounds are and when the next one comes")
{
    CTriggerFixture fixture({{{"ActionType", std::int32_t{1}},
                              {"A00", std::string("One")},
                              {"A01", std::string("Two")},
                              {"SequenceDelayMin", 5.0F},
                              {"SequenceDelayMax", 5.0F}},
                             {{"ActionType", std::int32_t{1}}, {"Sample", std::string("One")}, {"Looped", true}},
                             Music("Two")});
    fixture.Fire();
    fixture.Hear(1.2, OUTSIDE);
    fixture.m_sounds.Play("Quiet", {.position = amber::SVector3{0.0F, 30.0F, 0.0F}});
    const std::vector<SSoundRow> vecRows = GetSoundRows(fixture.m_sounds, fixture.m_player);
    // The music is over.
    REQUIRE(vecRows.size() == 3);
    CHECK(vecRows[0].szKind == std::string("Ambient"));
    CHECK(vecRows[0].strSound.empty());
    CHECK(vecRows[0].strTime.starts_with("in 4."));
    CHECK(vecRows[1].strLevel == "silent");
    CHECK(vecRows[1].bSilent);
    CHECK(vecRows[1].strTime.ends_with("loop"));
    // 3 m of 30.
    CHECK(vecRows[2].szKind == std::string("Console"));
    CHECK(vecRows[2].strLevel == "-20 dB");
    CHECK_FALSE(vecRows[2].placement);
}

TEST_CASE("the player of the triggers tells of music that was left out")
{
    CTriggerFixture fixture({Music("One")});
    const std::size_t uSecond = fixture.AddCopy();
    fixture.Fire();
    fixture.Hear(0.2);
    CHECK_FALSE(fixture.m_player.GetLeftOutMusic());
    fixture.Fire(uSecond);
    fixture.Hear(0.5);
    const auto& music = fixture.m_player.GetLeftOutMusic();
    REQUIRE(music);
    CHECK(music->uPlacement == uSecond);
    CHECK(music->strName == "One");
    CHECK(music->dSince == doctest::Approx(0.5));
    fixture.m_player.StopAll();
    CHECK_FALSE(fixture.m_player.GetLeftOutMusic());
}
