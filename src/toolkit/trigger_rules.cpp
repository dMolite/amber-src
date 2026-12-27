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

std::optional<ETriggerCondition> FindCondition(const formats::SValueTable& table, std::uint32_t uSet,
                                               std::string_view strClass)
{
    if (strClass == "CStartTrigger")
    {
        return ETriggerCondition::START;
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
    const bool* pPoint = formats::FindMemberAs<bool>(table, uSet, "PointTrigger");
    rule.bWholeBody = pPoint != nullptr && !*pPoint;
    rule.bExpression = formats::FindMember(table, uSet, "FireExpression") != nullptr;
    if (const auto* pCount = formats::FindMemberAs<std::int32_t>(table, uSet, "FireCount"))
    {
        rule.iFireCount = *pCount;
    }
    const float* pPeriod = formats::FindMemberAs<float>(table, uSet, "RepeatPeriod");
    if (pPeriod != nullptr && std::isfinite(*pPeriod))
    {
        rule.flRepeatPeriod = std::max(*pPeriod, 0.0F);
    }
    return rule;
}

} // namespace amber::toolkit
