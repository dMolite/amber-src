/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_states_test.cpp
 * Purpose: Tests of the firing of triggers while the player moves.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/trigger_states.hpp"

#include "formats/crc32.hpp"
#include "formats/value_table.hpp"
#include "toolkit/level_structure.hpp"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using amber::toolkit::ETriggerCondition;
using amber::toolkit::ETriggerVolume;

namespace
{

constexpr std::size_t PLACEMENT = 7;
constexpr double STEP = 0.1;
constexpr amber::STriggerPlayer INSIDE = {.position = {0.0F, 0.0F, 0.0F}};
constexpr amber::STriggerPlayer OUTSIDE = {.position = {9.0F, 0.0F, 0.0F}};

amber::CTriggerStates Watch(const amber::toolkit::STriggerRule& rule)
{
    const amber::STriggerVolume volume{ETriggerVolume::SPHERE, {}, {}, 5.0F, {}};
    return amber::CTriggerStates({{.uPlacement = PLACEMENT, .rule = rule, .volume = volume}});
}

bool Fires(amber::CTriggerStates& states, const amber::STriggerPlayer& player, double dSeconds = STEP)
{
    const std::vector<std::size_t> vecFired = states.Update(player, dSeconds);
    CHECK((vecFired.empty() || vecFired == std::vector{PLACEMENT}));
    return !vecFired.empty();
}

} // namespace

TEST_CASE("the player enters where the game was measured to notice it")
{
    // Trig_VA031-00 of testscene; the places are those of the eyes, from the
    // outside to the inside, see docs/formats/triggers.md.
    const amber::STriggerVolume point{ETriggerVolume::SPHERE, {49.851F, 28.445F, 8.16F}, {}, 7.842F, {}};
    struct SPlace
    {
        amber::SVector3 eyes;
        bool bPoint;
        bool bBody;
    };
    constexpr std::array<SPlace, 6> PLACES = {{{{57.28F, 31.91F, 12.743F}, false, false},
                                               {{56.83F, 31.70F, 12.707F}, false, true},
                                               {{56.47F, 31.53F, 12.680F}, false, true},
                                               {{56.29F, 31.45F, 12.679F}, false, true},
                                               {{56.10F, 31.36F, 12.678F}, false, true},
                                               {{55.92F, 31.28F, 12.665F}, true, true}}};
    for (const SPlace& place : PLACES)
    {
        CAPTURE(place.eyes.flX);
        const amber::STriggerPlayer player = amber::GetTriggerPlayer(place.eyes);
        amber::STriggerVolume volume = point;
        CHECK(amber::IsInside(volume, player) == place.bPoint);
        CHECK((amber::GetPlayerDistance(volume, player) <= 0.0F) == place.bPoint);
        volume.bWholeBody = true;
        CHECK(amber::IsInside(volume, player) == place.bBody);
        CHECK((amber::GetPlayerDistance(volume, player) <= 0.0F) == place.bBody);
    }
}

TEST_CASE("an enter trigger fires once for each visit, also when the level starts inside")
{
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_ENTERS});
    CHECK(Fires(states, INSIDE));
    CHECK_FALSE(Fires(states, INSIDE));
    CHECK_FALSE(Fires(states, OUTSIDE));
    CHECK(Fires(states, INSIDE));
    REQUIRE(states.Find(PLACEMENT) != nullptr);
    CHECK(states.Find(PLACEMENT)->bInside);
    CHECK(states.Find(PLACEMENT)->uFired == 2);
    CHECK(states.Find(PLACEMENT)->dSinceFired == 0.0);
    CHECK(states.Find(PLACEMENT)->iFiresLeft == -1);
    CHECK(states.Find(PLACEMENT + 1) == nullptr);
}

TEST_CASE("a leave trigger fires only after the player was inside")
{
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_LEAVES});
    CHECK_FALSE(Fires(states, OUTSIDE));
    CHECK_FALSE(Fires(states, INSIDE));
    CHECK(Fires(states, OUTSIDE));
    CHECK_FALSE(Fires(states, OUTSIDE));
}

TEST_CASE("the fire count limits a trigger until the level starts again")
{
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_ENTERS, .iFireCount = 1});
    CHECK(Fires(states, INSIDE));
    CHECK_FALSE(Fires(states, OUTSIDE));
    CHECK_FALSE(Fires(states, INSIDE));
    CHECK(states.Find(PLACEMENT)->iFiresLeft == 0);
    CHECK(states.Find(PLACEMENT)->dSinceFired == doctest::Approx(2.0 * STEP));
    states.Reset();
    CHECK(states.Find(PLACEMENT)->uFired == 0);
    CHECK(Fires(states, INSIDE));
}

TEST_CASE("a trigger with a repeat period fires as often as in the game while the player stays")
{
    // Measured: 11 times in the first 30 seconds with a period of 3.
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_INSIDE, .flRepeatPeriod = 3.0F});
    // A step that does not divide the period, so that errors would add up.
    constexpr double FRAME = 0.07;
    int iFired = 0;
    for (double dTime = 0.0; dTime < 30.5; dTime += FRAME)
    {
        iFired += Fires(states, INSIDE, FRAME) ? 1 : 0;
    }
    CHECK(iFired == 11);
}

TEST_CASE("a trigger without a repeat period fires once while the player stays")
{
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_INSIDE});
    CHECK(Fires(states, INSIDE));
    CHECK_FALSE(Fires(states, INSIDE));
    CHECK_FALSE(Fires(states, OUTSIDE));
    CHECK(Fires(states, INSIDE));
}

TEST_CASE("the repeat period holds back a player who comes back too soon")
{
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_ENTERS, .flRepeatPeriod = 1.0F});
    CHECK(Fires(states, INSIDE));
    CHECK_FALSE(Fires(states, OUTSIDE));
    CHECK_FALSE(Fires(states, INSIDE));
    CHECK_FALSE(Fires(states, OUTSIDE, 2.0));
    CHECK(Fires(states, INSIDE));
}

TEST_CASE("a start trigger fires in the first step only and needs no volume")
{
    amber::CTriggerStates states({{.uPlacement = PLACEMENT, .rule = {.eCondition = ETriggerCondition::START}}});
    CHECK(Fires(states, OUTSIDE));
    CHECK_FALSE(Fires(states, OUTSIDE));
    states.Reset();
    CHECK(Fires(states, OUTSIDE));
}

TEST_CASE("a trigger with an expression does not fire but knows whether the player is inside")
{
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_ENTERS, .bExpression = true});
    CHECK_FALSE(Fires(states, INSIDE));
    CHECK(states.Find(PLACEMENT)->bInside);
}

TEST_CASE("the watched triggers of a level know their volumes and the fire counts of the scene file")
{
    namespace formats = amber::formats;
    amber::toolkit::SLevelStructure structure;
    formats::SValueTable& table = structure.table;
    table.vecStrings = {{"Set", 1}, {"PlayerEnterTrigger", 1}, {"FireCount", 1}};
    table.vecValues = {{0, 0, false},
                       {1, 0, true},
                       {2, 0, std::int32_t{2}},
                       {0, 0, formats::ValueGroup{1, 2}},
                       {0, 0, formats::ValueGroup{2}}};
    const auto Add = [&structure](const std::string& strName, const std::string& strClass, std::uint32_t uSet)
    {
        amber::toolkit::SLevelPlacement& placement = structure.vecPlacements.emplace_back();
        placement.strName = strName;
        placement.strClass = strClass;
        placement.placement.uPropertySet = uSet;
    };
    Add("Rock", "", 0);
    Add("Fresh", "CLocationTrigger", 3);
    Add("Used", "CLocationTrigger", 3);
    Add("Never", "CLocationTrigger", 4);
    Add("Start", "CStartTrigger", 4);

    amber::SLevel level;
    level.vecModels.emplace_back().mesh.vecVertices = {{{-1.0F, -1.0F, -1.0F}, {}, {}}, {{1.0F, 1.0F, 1.0F}, {}, {}}};
    level.vecPlacements.push_back({.uModel = 0,
                                   .position = {5.0F, 0.0F, 0.0F},
                                   .rotation = {},
                                   .flScale = 3.0F,
                                   .bHidden = true,
                                   .uPlacement = 1});
    level.vecPlacements.back().volume = ETriggerVolume::SPHERE;

    const std::vector<amber::SWatchedTrigger> vecWatched =
        amber::FindWatchedTriggers(structure, level, {{formats::Crc32OfText("Used"), 0}});
    REQUIRE(vecWatched.size() == 3);
    CHECK(vecWatched[0].uPlacement == 1);
    CHECK(vecWatched[0].rule.iFireCount == 2);
    REQUIRE(vecWatched[0].volume.has_value());
    CHECK(vecWatched[0].volume->position.flX == 5.0F);
    CHECK(vecWatched[1].uPlacement == 2);
    CHECK(vecWatched[1].rule.iFireCount == 0);
    CHECK_FALSE(vecWatched[1].volume.has_value());
    CHECK(vecWatched[2].uPlacement == 4);
    CHECK(vecWatched[2].rule.eCondition == ETriggerCondition::START);
}
