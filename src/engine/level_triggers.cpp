/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_triggers.cpp
 * Purpose: The firing triggers of a level, see level_triggers.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/level_triggers.hpp"

#include "audio/audio_device.hpp"
#include "core/log.hpp"
#include "engine/level_sounds.hpp"
#include "engine/trigger_sounds.hpp"
#include "engine/trigger_texts.hpp"
#include "toolkit/files.hpp"
#include "toolkit/scene_blocks.hpp"
#include "viewer/world_viewer.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <utility>
#include <vector>

namespace amber
{

namespace
{

// The hint that the trigger at uPlacement sets, if it does.
std::optional<std::int32_t> FindHint(const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
                                     std::size_t uPlacement)
{
    const auto it = triggers.byPlacement.find(uPlacement);
    return it == triggers.byPlacement.end()
               ? std::nullopt
               : toolkit::FindHintAction(structure.table, triggers.vecTriggers[it->second]);
}

// Changes the reverb if the trigger at uPlacement does so.
void FireReverb(CAudioDevice& audio, const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
                std::size_t uPlacement)
{
    const auto it = triggers.byPlacement.find(uPlacement);
    if (it == triggers.byPlacement.end())
    {
        return;
    }
    if (const auto action = toolkit::FindReverbAction(structure.table, triggers.vecTriggers[it->second]))
    {
        LogDebug("Reverb: environment {}, volume {}, decay {:.2f} s, damping {:.2f}", action->iEnvironment,
                 action->flVolume ? std::format("{:.2f}", *action->flVolume) : "of the room", action->flDecay,
                 action->flDamping);
        audio.SetReverb({.iEnvironment = action->iEnvironment,
                         .flVolume = action->flVolume,
                         .flDecay = action->flDecay,
                         .flDamping = action->flDamping});
    }
}

} // namespace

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
    m_hint.reset();
    m_triggerTexts.Clear();
    m_audio.SetReverb({});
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
        // First, so that it counts for the sounds of the same trigger.
        FireReverb(m_audio, *pStructure, world.GetTriggers(), uPlacement);
        const std::optional<std::size_t> drawn = world.GetWorld().FindPlacement(uPlacement);
        m_triggerSounds.Fire(*pStructure, world.GetTriggers(), uPlacement,
                             drawn ? world.GetWorld().FindVolume(*drawn) : nullptr);
        // This time counts already.
        m_triggerTexts.Fire(*pStructure, world.GetTriggers(), uPlacement, m_states.Find(uPlacement)->uFired - 1);
        if (const auto hint = FindHint(*pStructure, world.GetTriggers(), uPlacement))
        {
            LogDebug("Hint {}", *hint);
            m_hint = hint;
        }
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
        Stop();
    }
}

void CLevelTriggers::Reset()
{
    Stop();
    m_states.Reset();
}

void CLevelTriggers::Stop()
{
    m_triggerSounds.StopAll();
    m_hint.reset();
    m_triggerTexts.Clear();
    m_audio.SetReverb({});
}

} // namespace amber
