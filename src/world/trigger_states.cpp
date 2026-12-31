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

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace amber
{

namespace
{

using toolkit::ETriggerCondition;

} // namespace

std::vector<SWatchedTrigger> FindWatchedTriggers(const toolkit::SLevelStructure& structure,
                                                 const toolkit::SLevelTriggers& triggers, const SLevel& level,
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
        if (const auto read = triggers.byPlacement.find(i); read != triggers.byPlacement.end())
        {
            trigger.vecExpression = triggers.vecTriggers[read->second].vecExpression;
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
        m_vecStates.push_back({.iFiresLeft = trigger.rule.iFireCount, .dTimer = Choose(trigger.rule.lowTime)});
    }
    for (std::size_t i = 0; i < m_vecTriggers.size(); ++i)
    {
        m_vecStates[i].eExpression = CheckExpression(m_vecTriggers[i]);
    }
}

double CTriggerStates::Choose(const toolkit::STimeRange& range)
{
    return std::lerp(range.flMin, range.flMax, std::uniform_real_distribution<float>(0.0F, 1.0F)(m_random));
}

EExpression CTriggerStates::CheckExpression(const SWatchedTrigger& trigger) const
{
    if (!trigger.rule.bExpression)
    {
        return EExpression::NONE;
    }
    if (trigger.vecExpression.empty())
    {
        return EExpression::UNKNOWN;
    }
    bool bHolds = false;
    for (const toolkit::SExpressionTerm& term : trigger.vecExpression)
    {
        const STriggerState* pState = term.placement ? Find(*term.placement) : nullptr;
        if (pState == nullptr)
        {
            return EExpression::UNKNOWN;
        }
        const bool bTerm = (term.bNow ? pState->bInside : pState->uFired > 0) != term.bNot;
        // From left to right; no level mixes the two operators.
        if (term.cOperator == '&')
        {
            bHolds = bHolds && bTerm;
        }
        else
        {
            bHolds = bHolds || bTerm;
        }
    }
    return bHolds ? EExpression::HOLDS : EExpression::FAILS;
}

std::vector<std::size_t> CTriggerStates::Update(const STriggerPlayer& player, double dSeconds)
{
    // First where the player is, as expressions ask for that of any trigger.
    std::vector<bool> vecWasInside(m_vecTriggers.size());
    for (std::size_t i = 0; i < m_vecTriggers.size(); ++i)
    {
        const std::optional<STriggerVolume>& volume = m_vecTriggers[i].volume;
        STriggerState& state = m_vecStates[i];
        vecWasInside[i] = std::exchange(state.bInside, volume && IsInside(*volume, player));
        state.bFiredInside = state.bFiredInside && state.bInside;
        state.dPause -= dSeconds;
        state.dTimer -= dSeconds;
        if (state.uFired > 0)
        {
            state.dSinceFired += dSeconds;
        }
    }

    std::vector<std::size_t> vecFired;
    for (std::size_t i = 0; i < m_vecTriggers.size(); ++i)
    {
        const SWatchedTrigger& trigger = m_vecTriggers[i];
        const toolkit::STriggerRule& rule = trigger.rule;
        STriggerState& state = m_vecStates[i];
        const bool bWasInside = vecWasInside[i];
        state.eExpression = CheckExpression(trigger);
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
                bDue = state.bInside && (!state.bFiredInside || rule.flRepeatPeriod > 0.0F);
                break;
            case ETriggerCondition::PLAYER_LEAVES:
                bDue = bWasInside && !state.bInside;
                break;
            case ETriggerCondition::TIMER:
                bDue = state.dTimer <= 0.0;
                if (bDue)
                {
                    // That it runs on while its expression fails is an assumption.
                    state.dTimer += Choose(rule.highTime) + Choose(rule.lowTime);
                }
                break;
        }
        // That the period also holds back a trigger the player enters again is
        // an assumption.
        const bool bAllowed = state.eExpression == EExpression::NONE || state.eExpression == EExpression::HOLDS;
        if (!bDue || !bAllowed || state.iFiresLeft == 0 || state.dPause > 0.0)
        {
            continue;
        }
        if (state.iFiresLeft > 0)
        {
            --state.iFiresLeft;
        }
        ++state.uFired;
        state.dSinceFired = 0.0;
        // If the last period ended within this step, the rest of the step belongs
        // to the next one, else the steps would add up to a longer period.
        const double dRest = state.dPause > -dSeconds ? state.dPause : 0.0;
        state.dPause = std::max(dRest + rule.flRepeatPeriod, 0.0);
        state.bFiredInside = state.bInside;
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
