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
#include <utility>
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

using amber::EExpression;
using Fired = std::vector<std::size_t>;

constexpr std::size_t OTHER = 3;
constexpr amber::STriggerPlayer AT_LINKED = INSIDE;
constexpr amber::STriggerPlayer AT_OTHER = {.position = {20.0F, 0.0F, 0.0F}};

// The trigger OTHER, which fires when the player enters, and PLACEMENT with an
// expression.
class CLinkedTriggers
{
public:
    CLinkedTriggers(const amber::toolkit::STriggerRule& rule, std::vector<amber::toolkit::SExpressionTerm> vecTerms,
                    float flRadius = 5.0F)
        : m_states({{.uPlacement = OTHER,
                     .rule = {.eCondition = ETriggerCondition::PLAYER_ENTERS},
                     .volume = amber::STriggerVolume{ETriggerVolume::SPHERE, AT_OTHER.position, {}, 5.0F, {}}},
                    {.uPlacement = PLACEMENT,
                     .rule = rule,
                     .volume = amber::STriggerVolume{ETriggerVolume::SPHERE, AT_LINKED.position, {}, flRadius, {}},
                     .vecExpression = std::move(vecTerms)}})
    {
    }

    Fired Step(const amber::STriggerPlayer& player)
    {
        return m_states.Update(player, STEP);
    }

    EExpression GetExpression() const
    {
        return m_states.Find(PLACEMENT)->eExpression;
    }

private:
    amber::CTriggerStates m_states;
};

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

TEST_CASE("a timer fires after its low time, and then after both")
{
    amber::CTriggerStates states({{.uPlacement = PLACEMENT,
                                   .rule = {.eCondition = ETriggerCondition::TIMER,
                                            .iFireCount = 3,
                                            .lowTime = {.flMin = 1.0F, .flMax = 1.0F},
                                            .highTime = {.flMin = 2.0F, .flMax = 2.0F}}}});
    CHECK_FALSE(Fires(states, OUTSIDE, 0.75));
    CHECK(Fires(states, OUTSIDE, 0.5));
    // The rest of a step counts for the next time.
    CHECK_FALSE(Fires(states, OUTSIDE, 2.5));
    CHECK(Fires(states, OUTSIDE, 0.25));
    CHECK(Fires(states, OUTSIDE, 3.0));
    CHECK_FALSE(Fires(states, OUTSIDE, 3.0));
    states.Reset();
    CHECK_FALSE(Fires(states, OUTSIDE, 0.75));
    CHECK(Fires(states, OUTSIDE, 0.5));
}

TEST_CASE("a timer chooses its times between the limits")
{
    for (int i = 0; i < 50; ++i)
    {
        amber::CTriggerStates states(
            {{.uPlacement = PLACEMENT,
              .rule = {.eCondition = ETriggerCondition::TIMER, .lowTime = {.flMin = 3.5F, .flMax = 4.0F}}}});
        CHECK_FALSE(Fires(states, OUTSIDE, 3.4));
        CHECK(Fires(states, OUTSIDE, 0.7));
    }
}

TEST_CASE("a trigger whose expression cannot be read does not fire but knows whether the player is inside")
{
    amber::CTriggerStates states = Watch({.eCondition = ETriggerCondition::PLAYER_ENTERS, .bExpression = true});
    CHECK_FALSE(Fires(states, INSIDE));
    CHECK(states.Find(PLACEMENT)->bInside);
    CHECK((states.Find(PLACEMENT)->eExpression == amber::EExpression::UNKNOWN));
}

TEST_CASE("a trigger that waits for another one keeps its count until then")
{
    // Tested in be: TrigVH005-00 is silent before TrigVA006-00 has fired, also
    // for a player who was there before, and speaks afterwards.
    CLinkedTriggers linked({.eCondition = ETriggerCondition::PLAYER_ENTERS, .bExpression = true, .iFireCount = 1},
                           {{.placement = OTHER}});
    CHECK(linked.Step(AT_LINKED) == Fired{});
    CHECK((linked.GetExpression() == EExpression::FAILS));
    CHECK(linked.Step(AT_OTHER) == Fired{OTHER});
    CHECK(linked.Step(OUTSIDE) == Fired{});
    CHECK((linked.GetExpression() == EExpression::HOLDS));
    CHECK(linked.Step(AT_LINKED) == Fired{PLACEMENT});
    CHECK(linked.Step(OUTSIDE) == Fired{});
    CHECK(linked.Step(AT_LINKED) == Fired{});
}

TEST_CASE("the signs of an expression negate it and ask for now")
{
    const amber::toolkit::STriggerRule rule{.eCondition = ETriggerCondition::PLAYER_ENTERS, .bExpression = true};
    SUBCASE("not fired")
    {
        CLinkedTriggers linked(rule, {{.bNot = true, .placement = OTHER}});
        CHECK(linked.Step(AT_LINKED) == Fired{PLACEMENT});
        CHECK(linked.Step(AT_OTHER) == Fired{OTHER});
        CHECK(linked.Step(AT_LINKED) == Fired{});
    }
    SUBCASE("inside now")
    {
        CLinkedTriggers linked(rule, {{.bNow = true, .placement = OTHER}});
        CHECK(linked.Step(AT_OTHER) == Fired{OTHER});
        // It fired, but the player has left it.
        CHECK(linked.Step(AT_LINKED) == Fired{});
    }
    SUBCASE("both fired")
    {
        CLinkedTriggers linked(rule, {{.placement = OTHER}, {.cOperator = '&', .bNot = true, .placement = PLACEMENT}});
        CHECK(linked.Step(AT_LINKED) == Fired{});
        CHECK(linked.Step(AT_OTHER) == Fired{OTHER});
        CHECK(linked.Step(AT_LINKED) == Fired{PLACEMENT});
        CHECK(linked.Step(OUTSIDE) == Fired{});
        CHECK(linked.Step(AT_LINKED) == Fired{});
    }
    SUBCASE("one of two fired")
    {
        CLinkedTriggers linked(rule, {{.placement = PLACEMENT}, {.cOperator = '|', .placement = OTHER}});
        CHECK(linked.Step(AT_OTHER) == Fired{OTHER});
        CHECK(linked.Step(AT_LINKED) == Fired{PLACEMENT});
    }
    SUBCASE("a trigger that is not watched")
    {
        CLinkedTriggers linked(rule, {{.placement = OTHER}, {.cOperator = '|', .placement = OTHER + 1}});
        CHECK(linked.Step(AT_OTHER) == Fired{OTHER});
        CHECK(linked.Step(AT_LINKED) == Fired{});
        CHECK((linked.GetExpression() == EExpression::UNKNOWN));
    }
}

TEST_CASE("a trigger for a player who stays fires as soon as its expression holds")
{
    // Large enough to hold the other one.
    CLinkedTriggers linked({.eCondition = ETriggerCondition::PLAYER_INSIDE, .bExpression = true},
                           {{.placement = OTHER}}, 50.0F);
    CHECK(linked.Step(AT_LINKED) == Fired{});
    CHECK(linked.Step(AT_OTHER) == Fired{OTHER, PLACEMENT});
    CHECK(linked.Step(AT_LINKED) == Fired{});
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

    amber::toolkit::SLevelTriggers triggers;
    triggers.vecTriggers.push_back({.uPlacement = 2, .vecExpression = {{.strName = "Fresh", .placement = 1}}});
    triggers.byPlacement = {{2, 0}};

    const std::vector<amber::SWatchedTrigger> vecWatched =
        amber::FindWatchedTriggers(structure, triggers, level, {{formats::Crc32OfText("Used"), 0}});
    REQUIRE(vecWatched.size() == 3);
    CHECK(vecWatched[0].uPlacement == 1);
    CHECK(vecWatched[0].rule.iFireCount == 2);
    REQUIRE(vecWatched[0].volume.has_value());
    CHECK(vecWatched[0].volume->position.flX == 5.0F);
    CHECK(vecWatched[1].uPlacement == 2);
    CHECK(vecWatched[1].rule.iFireCount == 0);
    CHECK(vecWatched[0].vecExpression.empty());
    REQUIRE(vecWatched[1].vecExpression.size() == 1);
    CHECK(vecWatched[1].vecExpression[0].placement == 1U);
    CHECK_FALSE(vecWatched[1].volume.has_value());
    CHECK(vecWatched[2].uPlacement == 4);
    CHECK(vecWatched[2].rule.eCondition == ETriggerCondition::START);
}
