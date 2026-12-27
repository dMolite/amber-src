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

#include "math/vector.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/trigger_rules.hpp"
#include "world/level.hpp"
#include "world/trigger_volume.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace amber
{

// The player as location triggers see it.
struct STriggerPlayer
{
    // Below the eyes, about 0.85 above the ground.
    SVector3 position{};
    // How far the body reaches from there: the scale of the placement of the
    // player, the same in all levels. That it is a sphere is an assumption.
    float flRadius = 1.035F;
};

STriggerPlayer GetTriggerPlayer(const SVector3& eyes);

// Whether the point of the player is inside, or with bWholeBody a part of the
// body.
bool IsInside(const STriggerVolume& volume, const STriggerPlayer& player, bool bWholeBody);

struct SWatchedTrigger
{
    // Position in toolkit::SLevelStructure::vecPlacements.
    std::size_t uPlacement = 0;
    toolkit::STriggerRule rule{};
    // Without one, the player is never inside.
    std::optional<STriggerVolume> volume{};
};

// The triggers of the level that ReadTriggerRule has a rule for. fireCounts are
// those of the scene file, see toolkit::ReadFireCounts; a trigger that is not
// among them keeps the count of its properties.
std::vector<SWatchedTrigger> FindWatchedTriggers(const toolkit::SLevelStructure& structure, const SLevel& level,
                                                 const std::unordered_map<std::uint32_t, std::int32_t>& fireCounts);

struct STriggerState
{
    bool bInside = false;
    // Negative for no limit.
    std::int32_t iFiresLeft = -1;
    std::uint32_t uFired = 0;
    // Until it may fire again; not above 0 if it may.
    double dPause = 0.0;
};

class CTriggerStates
{
public:
    CTriggerStates() = default;
    explicit CTriggerStates(std::vector<SWatchedTrigger> vecTriggers);

    // To be called once per step. Returns the placements of the triggers that
    // fire now, in the order of the list. The first call is the start of the
    // level. Triggers with a FireExpression never fire yet.
    std::vector<std::size_t> Update(const STriggerPlayer& player, double dSeconds);

    // Back to the start of the level.
    void Reset();

    // nullptr if the trigger at uPlacement is not in the list.
    const STriggerState* Find(std::size_t uPlacement) const;

private:
    std::vector<SWatchedTrigger> m_vecTriggers;
    // One for each trigger.
    std::vector<STriggerState> m_vecStates;
    bool m_bStarted = false;
};

} // namespace amber
