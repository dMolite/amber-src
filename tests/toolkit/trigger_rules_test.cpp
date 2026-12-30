/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_rules_test.cpp
 * Purpose: Tests of reading what makes a trigger fire.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/trigger_rules.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;
using toolkit::ETriggerCondition;

namespace
{

using Property = std::pair<std::string, std::variant<bool, std::int32_t, float, std::string>>;

std::optional<toolkit::STriggerRule> Read(std::string_view strClass, const std::vector<Property>& vecProperties)
{
    formats::SValueTable table;
    table.vecStrings.push_back({"Set", 1});
    formats::ValueGroup members;
    for (const auto& [strName, content] : vecProperties)
    {
        const auto uName = static_cast<std::uint32_t>(table.vecStrings.size());
        table.vecStrings.push_back({strName, 1});
        members.push_back(static_cast<std::uint32_t>(table.vecValues.size()));
        formats::SValue& value = table.vecValues.emplace_back();
        value.uName = uName;
        std::visit([&value](const auto& held) { value.content = held; }, content);
    }
    const auto uSet = static_cast<std::uint32_t>(table.vecValues.size());
    table.vecValues.push_back({0, 0, std::move(members)});
    return toolkit::ReadTriggerRule(table, uSet, strClass);
}

} // namespace

TEST_CASE("a location trigger fires by the condition it has for the player")
{
    const auto enter = Read("CLocationTrigger", {{"PlayerEnterTrigger", true}});
    REQUIRE(enter.has_value());
    CHECK(enter->eCondition == ETriggerCondition::PLAYER_ENTERS);
    CHECK_FALSE(enter->bExpression);
    CHECK(enter->iFireCount == -1);
    CHECK(enter->flRepeatPeriod == 0.0F);

    const auto inside = Read("CLocationTrigger", {{"PlayerInTrigger", true},
                                                  {"FireCount", std::int32_t{3}},
                                                  {"RepeatPeriod", 1.5F},
                                                  {"FireExpression", std::string("Other")}});
    REQUIRE(inside.has_value());
    CHECK(inside->eCondition == ETriggerCondition::PLAYER_INSIDE);
    CHECK(inside->bExpression);
    CHECK(inside->iFireCount == 3);
    CHECK(inside->flRepeatPeriod == 1.5F);

    // The value false does not switch a condition off.
    const auto leave = Read("CLocationTrigger", {{"PlayerLeaveTrigger", false}});
    REQUIRE(leave.has_value());
    CHECK(leave->eCondition == ETriggerCondition::PLAYER_LEAVES);
}

TEST_CASE("a timer trigger has two times between limits")
{
    const auto timer = Read("CTimerTrigger", {{"MaxLowTime", 4.0F},
                                              {"MinLowTime", 3.5F},
                                              {"MinHighTime", 2.0F},
                                              {"FireExpression", std::string("!One")},
                                              {"FireCount", std::int32_t{4}}});
    REQUIRE(timer.has_value());
    CHECK(timer->eCondition == ETriggerCondition::TIMER);
    CHECK(timer->bExpression);
    CHECK(timer->iFireCount == 4);
    CHECK(timer->lowTime.flMin == 3.5F);
    CHECK(timer->lowTime.flMax == 4.0F);
    // Without the other limit there is no choice.
    CHECK(timer->highTime.flMin == 2.0F);
    CHECK(timer->highTime.flMax == 2.0F);
}

TEST_CASE("only timers, start triggers and the conditions for the player give a rule")
{
    const auto start = Read("CStartTrigger", {{"FireCount", std::int32_t{1}}});
    REQUIRE(start.has_value());
    CHECK(start->eCondition == ETriggerCondition::START);
    CHECK(start->iFireCount == 1);

    CHECK_FALSE(Read("CLocationTrigger", {}).has_value());
    CHECK_FALSE(Read("CLocationTrigger", {{"CreatureEnterTrigger", true}}).has_value());
    CHECK_FALSE(Read("CBooleanTrigger", {{"PlayerEnterTrigger", true}}).has_value());
}
