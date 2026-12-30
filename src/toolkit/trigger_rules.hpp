/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_rules.hpp
 * Purpose: What makes a trigger fire when only the player and the time count.
 * Source:  docs/formats/triggers.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/value_table.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace amber::toolkit
{

enum class ETriggerCondition
{
    // The level starts: the class CStartTrigger.
    START,
    // The player comes into the volume, also by starting inside.
    PLAYER_ENTERS,
    PLAYER_INSIDE,
    PLAYER_LEAVES,
    // Again and again after a time: the class CTimerTrigger.
    TIMER
};

// A time between two limits, which chance decides, in seconds.
struct STimeRange
{
    float flMin = 0.0F;
    float flMax = 0.0F;
};

struct STriggerRule
{
    ETriggerCondition eCondition = ETriggerCondition::START;
    // A FireExpression has to hold too.
    bool bExpression = false;
    // How often it fires, negative for always. The game takes the number from
    // the scene file instead, see ReadFireCounts.
    std::int32_t iFireCount = -1;
    // The least seconds from one firing to the next, 0 without RepeatPeriod.
    float flRepeatPeriod = 0.0F;
    // Of a timer. It fires after the low time and starts over after the high
    // one. Which comes first is an assumption: in the only level where it can be
    // seen, both have the same limits.
    STimeRange lowTime{};
    STimeRange highTime{};
};

// A property that is a time; 0 without it.
float ReadSeconds(const formats::SValueTable& table, std::uint32_t uGroup, std::string_view strName);

// The rule of the trigger of the class strClass with the property set at uSet
// of the table; nothing for one that waits for something else, such as an
// object, a creature or another trigger. FireDelay is left out: the location
// triggers that have it wait for 0.01 seconds.
std::optional<STriggerRule> ReadTriggerRule(const formats::SValueTable& table, std::uint32_t uSet,
                                            std::string_view strClass);

} // namespace amber::toolkit
