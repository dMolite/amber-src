/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_triggers.cpp
 * Purpose: The firing triggers of a level, see level_triggers.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/level_triggers.hpp"

#include "core/log.hpp"
#include "engine/level_sounds.hpp"
#include "engine/trigger_sounds.hpp"
#include "toolkit/files.hpp"
#include "toolkit/scene_blocks.hpp"
#include "viewer/world_viewer.hpp"

#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace amber
{

void CLevelTriggers::Open(const CWorldViewer& world, const std::string& strLevelPath)
{
    Close();
    const toolkit::SLevelStructure* pStructure = world.GetStructure();
    const formats::CContainer* pLevel = world.GetContainer();
    if (pStructure == nullptr || pLevel == nullptr)
    {
        return;
    }
    std::string strError;
    const auto fireCounts = toolkit::ReadLevelFireCounts(toolkit::PathFromUtf8(strLevelPath), *pLevel, strError);
    if (!fireCounts)
    {
        LogWarning("How often triggers fire comes from the level file: {}", strError);
    }
    std::vector<SWatchedTrigger> vecTriggers =
        FindWatchedTriggers(*pStructure, world.GetTriggers(), world.GetWorld().GetLevel(),
                            fireCounts.value_or(decltype(fireCounts)::value_type{}));
    LogInfo("{} triggers wait for the player or the start of the level", vecTriggers.size());
    m_states = CTriggerStates(std::move(vecTriggers));
}

void CLevelTriggers::Close()
{
    m_states = {};
}

void CLevelTriggers::Update(const CWorldViewer& world, double dSeconds)
{
    const toolkit::SLevelStructure* pStructure = world.GetStructure();
    if (!m_bEnabled || pStructure == nullptr || m_levelSounds.IsLoading())
    {
        return;
    }
    for (const std::size_t uPlacement : m_states.Update(GetTriggerPlayer(world.GetCamera().position), dSeconds))
    {
        LogDebug("Trigger '{}' fires", pStructure->vecPlacements[uPlacement].strName);
        const std::optional<std::size_t> drawn = world.GetWorld().FindPlacement(uPlacement);
        m_triggerSounds.Fire(*pStructure, world.GetTriggers(), uPlacement,
                             drawn ? world.GetWorld().FindVolume(*drawn) : nullptr);
    }
}

void CLevelTriggers::SetEnabled(bool bEnabled)
{
    if (bEnabled == m_bEnabled)
    {
        return;
    }
    m_bEnabled = bEnabled;
    if (bEnabled)
    {
        Reset();
    }
    else
    {
        m_triggerSounds.StopAll();
    }
}

void CLevelTriggers::Reset()
{
    m_triggerSounds.StopAll();
    m_states.Reset();
}

} // namespace amber
