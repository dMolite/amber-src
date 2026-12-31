/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_states.hpp
 * Purpose: Finds out which triggers fire while the player moves through the
 *          level. Does not know what they do.
 * Source:  Our own tests of the game, see docs/formats/triggers.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/trigger_rules.hpp"
#include "world/level.hpp"
#include "world/trigger_volume.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <unordered_map>
#include <vector>

namespace amber
{

struct SWatchedTrigger
{
    // Position in toolkit::SLevelStructure::vecPlacements.
    std::size_t uPlacement = 0;
    toolkit::STriggerRule rule{};
    // Without one, the player is never inside.
    std::optional<STriggerVolume> volume{};
    // Of the FireExpression, for a rule that has one.
    std::vector<toolkit::SExpressionTerm> vecExpression{};
};

// The triggers of the level that ReadTriggerRule has a rule for. triggers are
// those of the structure, for their expressions. fireCounts are
// those of the scene file, see toolkit::ReadFireCounts; a trigger that is not
// among them keeps the count of its properties.
std::vector<SWatchedTrigger> FindWatchedTriggers(const toolkit::SLevelStructure& structure,
                                                 const toolkit::SLevelTriggers& triggers, const SLevel& level,
                                                 const std::unordered_map<std::uint32_t, std::int32_t>& fireCounts);

// What the FireExpression of a trigger says.
enum class EExpression
{
    // It has none.
    NONE,
    HOLDS,
    FAILS,
    // It asks for a trigger that is not in the list, or cannot be read.
    UNKNOWN
};

struct STriggerState
{
    bool bInside = false;
    // Since the player came in.
    bool bFiredInside = false;
    // When it was last asked for. The trigger does not fire if it fails or is
    // unknown.
    EExpression eExpression = EExpression::NONE;
    // Negative for no limit.
    std::int32_t iFiresLeft = -1;
    std::uint32_t uFired = 0;
    // Of a timer, until it fires next.
    double dTimer = 0.0;
    // Until it may fire again; not above 0 if it may.
    double dPause = 0.0;
    // Since it fired last; only counted once it has.
    double dSinceFired = 0.0;
};

class CTriggerStates
{
public:
    CTriggerStates() = default;
    explicit CTriggerStates(std::vector<SWatchedTrigger> vecTriggers);

    // To be called once per step. Returns the placements of the triggers that
    // fire now, in the order of the list. The first call is the start of the
    // level. A trigger the player enters while its FireExpression fails does
    // not fire later, but keeps its count for the next time, as in the game.
    std::vector<std::size_t> Update(const STriggerPlayer& player, double dSeconds);

    // Back to the start of the level.
    void Reset();

    const std::vector<SWatchedTrigger>& GetTriggers() const
    {
        return m_vecTriggers;
    }

    // One for each of GetTriggers.
    const std::vector<STriggerState>& GetStates() const
    {
        return m_vecStates;
    }

    // nullptr if the trigger at uPlacement is not in the list.
    const STriggerState* Find(std::size_t uPlacement) const;

private:
    EExpression CheckExpression(const SWatchedTrigger& trigger) const;
    double Choose(const toolkit::STimeRange& range);

    std::vector<SWatchedTrigger> m_vecTriggers;
    // One for each trigger.
    std::vector<STriggerState> m_vecStates;
    bool m_bStarted = false;
    std::mt19937 m_random{std::random_device{}()};
};

} // namespace amber
