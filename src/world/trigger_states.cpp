/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_states.cpp
 * Purpose: The firing of triggers, see trigger_states.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/trigger_states.hpp"

#include "formats/crc32.hpp"
#include "world/player_start.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace amber
{

namespace
{

using toolkit::ETriggerCondition;

} // namespace

STriggerPlayer GetTriggerPlayer(const SVector3& eyes)
{
    return {.position = eyes - SVector3{0.0F, 0.0F, EYES_ABOVE_PLAYER}};
}

bool IsInside(const STriggerVolume& volume, const STriggerPlayer& player, bool bWholeBody)
{
    return bWholeBody ? GetEdgeDistance(volume, player.position) <= player.flRadius : Contains(volume, player.position);
}

std::vector<SWatchedTrigger> FindWatchedTriggers(const toolkit::SLevelStructure& structure, const SLevel& level,
                                                 const std::unordered_map<std::uint32_t, std::int32_t>& fireCounts)
{
    std::unordered_map<std::size_t, STriggerVolume> volumes;
    for (const SLevelPlacement& placement : level.vecPlacements)
    {
        if (const auto volume = GetTriggerVolume(placement, level.vecModels[placement.uModel]))
        {
            volumes.emplace(placement.uPlacement, *volume);
        }
    }
    std::vector<SWatchedTrigger> vecTriggers;
    for (std::size_t i = 0; i < structure.vecPlacements.size(); ++i)
    {
        const toolkit::SLevelPlacement& placement = structure.vecPlacements[i];
        const std::uint32_t uSet = placement.placement.uPropertySet;
        // 0 stands for none.
        const auto rule =
            uSet != 0 ? toolkit::ReadTriggerRule(structure.table, uSet, placement.strClass) : std::nullopt;
        if (!rule)
        {
            continue;
        }
        SWatchedTrigger& trigger = vecTriggers.emplace_back(SWatchedTrigger{.uPlacement = i, .rule = *rule});
        if (const auto count = fireCounts.find(formats::Crc32OfText(placement.strName)); count != fireCounts.end())
        {
            trigger.rule.iFireCount = count->second;
        }
        if (const auto volume = volumes.find(i); volume != volumes.end())
        {
            trigger.volume = volume->second;
        }
    }
    return vecTriggers;
}

CTriggerStates::CTriggerStates(std::vector<SWatchedTrigger> vecTriggers) : m_vecTriggers(std::move(vecTriggers))
{
    Reset();
}

void CTriggerStates::Reset()
{
    m_bStarted = false;
    m_vecStates.clear();
    for (const SWatchedTrigger& trigger : m_vecTriggers)
    {
        m_vecStates.push_back({.iFiresLeft = trigger.rule.iFireCount});
    }
}

std::vector<std::size_t> CTriggerStates::Update(const STriggerPlayer& player, double dSeconds)
{
    std::vector<std::size_t> vecFired;
    for (std::size_t i = 0; i < m_vecTriggers.size(); ++i)
    {
        const SWatchedTrigger& trigger = m_vecTriggers[i];
        const toolkit::STriggerRule& rule = trigger.rule;
        STriggerState& state = m_vecStates[i];
        const bool bWasInside =
            std::exchange(state.bInside, trigger.volume && IsInside(*trigger.volume, player, rule.bWholeBody));
        state.dPause -= dSeconds;

        // The player was inside before and stays there.
        const bool bStays = bWasInside && state.bInside;
        bool bDue = false;
        switch (rule.eCondition)
        {
            case ETriggerCondition::START:
                bDue = !m_bStarted;
                break;
            case ETriggerCondition::PLAYER_ENTERS:
                bDue = state.bInside && !bWasInside;
                break;
            case ETriggerCondition::PLAYER_INSIDE:
                // That it fires once per visit without a RepeatPeriod is an
                // assumption: in the levels such a trigger has a count of 1 or
                // is only asked for its state.
                bDue = state.bInside && (!bWasInside || rule.flRepeatPeriod > 0.0F);
                break;
            case ETriggerCondition::PLAYER_LEAVES:
                bDue = bWasInside && !state.bInside;
                break;
        }
        // That the period also holds back a trigger the player enters again is
        // an assumption.
        if (!bDue || rule.bExpression || state.iFiresLeft == 0 || state.dPause > 0.0)
        {
            continue;
        }
        if (state.iFiresLeft > 0)
        {
            --state.iFiresLeft;
        }
        ++state.uFired;
        // While the player stays, the steps must not add up to a longer period.
        state.dPause = bStays ? std::max(state.dPause + rule.flRepeatPeriod, 0.0) : rule.flRepeatPeriod;
        vecFired.push_back(trigger.uPlacement);
    }
    m_bStarted = true;
    return vecFired;
}

const STriggerState* CTriggerStates::Find(std::size_t uPlacement) const
{
    const auto trigger = std::ranges::find(m_vecTriggers, uPlacement, &SWatchedTrigger::uPlacement);
    return trigger != m_vecTriggers.end()
               ? &m_vecStates[static_cast<std::size_t>(std::distance(m_vecTriggers.begin(), trigger))]
               : nullptr;
}

} // namespace amber
