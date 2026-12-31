/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_rules.cpp
 * Purpose: The rules of triggers, see trigger_rules.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/trigger_rules.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace amber::toolkit
{

namespace
{

// A location trigger has one of these at most.
constexpr std::array<std::pair<std::string_view, ETriggerCondition>, 3> PLAYER_CONDITIONS = {
    {{"PlayerEnterTrigger", ETriggerCondition::PLAYER_ENTERS},
     {"PlayerInTrigger", ETriggerCondition::PLAYER_INSIDE},
     {"PlayerLeaveTrigger", ETriggerCondition::PLAYER_LEAVES}}};

STimeRange ReadTimeRange(const formats::SValueTable& table, std::uint32_t uSet, std::string_view strMin,
                         std::string_view strMax)
{
    const float flMin = ReadSeconds(table, uSet, strMin);
    return {.flMin = flMin, .flMax = std::max(ReadSeconds(table, uSet, strMax), flMin)};
}

std::optional<ETriggerCondition> FindCondition(const formats::SValueTable& table, std::uint32_t uSet,
                                               std::string_view strClass)
{
    if (strClass == "CStartTrigger")
    {
        return ETriggerCondition::START;
    }
    if (strClass == "CTimerTrigger")
    {
        return ETriggerCondition::TIMER;
    }
    if (strClass != "CLocationTrigger")
    {
        return std::nullopt;
    }
    // The value does not count, in the game false works as well.
    const auto condition = std::ranges::find_if(PLAYER_CONDITIONS, [&table, uSet](const auto& entry)
                                                { return formats::FindMember(table, uSet, entry.first) != nullptr; });
    return condition != PLAYER_CONDITIONS.end() ? std::optional(condition->second) : std::nullopt;
}

} // namespace

float ReadSeconds(const formats::SValueTable& table, std::uint32_t uGroup, std::string_view strName)
{
    const float* pSeconds = formats::FindMemberAs<float>(table, uGroup, strName);
    return pSeconds != nullptr && std::isfinite(*pSeconds) ? std::max(*pSeconds, 0.0F) : 0.0F;
}

std::optional<STriggerRule> ReadTriggerRule(const formats::SValueTable& table, std::uint32_t uSet,
                                            std::string_view strClass)
{
    const std::optional<ETriggerCondition> condition = FindCondition(table, uSet, strClass);
    if (!condition)
    {
        return std::nullopt;
    }
    STriggerRule rule;
    rule.eCondition = *condition;
    rule.bExpression = formats::FindMember(table, uSet, "FireExpression") != nullptr;
    if (const auto* pCount = formats::FindMemberAs<std::int32_t>(table, uSet, "FireCount"))
    {
        rule.iFireCount = *pCount;
    }
    rule.flRepeatPeriod = ReadSeconds(table, uSet, "RepeatPeriod");
    if (rule.eCondition == ETriggerCondition::TIMER)
    {
        rule.lowTime = ReadTimeRange(table, uSet, "MinLowTime", "MaxLowTime");
        rule.highTime = ReadTimeRange(table, uSet, "MinHighTime", "MaxHighTime");
    }
    return rule;
}

} // namespace amber::toolkit
