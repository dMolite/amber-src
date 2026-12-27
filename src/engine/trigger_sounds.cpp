/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_sounds.cpp
 * Purpose: The playing sounds of triggers, see trigger_sounds.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/trigger_sounds.hpp"

#include "core/log.hpp"
#include "viewer/world_viewer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace amber
{

namespace
{

using EKind = toolkit::SSoundAction::EKind;

// In decibels. By so much an ambient sound is quieter at the edge of its volume.
// This and all below was measured in the game, see docs/formats/triggers.md.
constexpr float EDGE_FALL = 40.0F;
// In decibels. A sound at an object is quieter than speech, even close by.
constexpr float OBJECT_VOLUME = -4.9F;

float FromDecibels(float flDecibels)
{
    return std::pow(10.0F, flDecibels / 20.0F);
}

// The game looks for the sounds of an action in one archive only. That music
// comes from Stream was not tested, but all of it is there.
std::string_view FindArchive(EKind eKind)
{
    switch (eKind)
    {
        case EKind::AMBIENT:
            return "ambient";
        case EKind::AT_OBJECT:
            return "Effects";
        case EKind::SPEECH:
        case EKind::MUSIC:
            break;
    }
    return "Stream";
}

// Where the sound of the action comes from; nothing for a flat one.
std::optional<SVector3> FindPosition(const toolkit::SLevelStructure& structure, const toolkit::SSoundAction& action,
                                     std::size_t uTrigger)
{
    if (action.bFromPlayer)
    {
        return std::nullopt;
    }
    if (action.emitter)
    {
        // An assumption for ambient sounds: two in the 10 levels name an
        // emitter, the motor of an elevator, and were not tested.
        return structure.vecPlacements[*action.emitter].placement.position;
    }
    if (action.eKind == EKind::AT_OBJECT)
    {
        // Without an emitter it comes from the trigger, also in the game.
        return structure.vecPlacements[uTrigger].placement.position;
    }
    // Speech and ambient sounds have no direction in the game. For music that
    // is an assumption.
    return std::nullopt;
}

} // namespace

float GetAmbientVolume(float flShare, float flFullShare)
{
    if (flShare >= 1.0F)
    {
        return 0.0F;
    }
    if (flShare <= flFullShare)
    {
        return 1.0F;
    }
    return FromDecibels(-EDGE_FALL * (flShare - flFullShare) / (1.0F - flFullShare));
}

bool CTriggerSounds::Play(const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
                          std::size_t uPlacement, const STriggerVolume* pVolume)
{
    const auto it = triggers.byPlacement.find(uPlacement);
    if (it == triggers.byPlacement.end())
    {
        LogWarning("The selected placement is no trigger");
        return false;
    }
    std::vector<toolkit::SSoundAction> vecActions =
        toolkit::FindSoundActions(structure.table, triggers.vecTriggers[it->second]);
    if (vecActions.empty())
    {
        LogWarning("The trigger has no sounds");
        return false;
    }
    if (!m_sounds.CanPlay())
    {
        return false;
    }
    Start(structure, std::move(vecActions), uPlacement, pVolume, false);
    return true;
}

void CTriggerSounds::Fire(const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
                          std::size_t uPlacement, const STriggerVolume* pVolume)
{
    const auto it = triggers.byPlacement.find(uPlacement);
    if (it == triggers.byPlacement.end() || !m_sounds.HasOutput() || m_sounds.IsLoading())
    {
        return;
    }
    std::vector<toolkit::SSoundAction> vecActions =
        toolkit::FindSoundActions(structure.table, triggers.vecTriggers[it->second]);
    const bool bEndless = std::ranges::any_of(vecActions, [](const toolkit::SSoundAction& action)
                                              { return action.bLooped || action.bSequence; });
    if (vecActions.empty() || (bEndless && IsPlaying(uPlacement)))
    {
        return;
    }
    Start(structure, std::move(vecActions), uPlacement, pVolume, true);
}

void CTriggerSounds::Start(const toolkit::SLevelStructure& structure, std::vector<toolkit::SSoundAction> vecActions,
                           std::size_t uPlacement, const STriggerVolume* pVolume, bool bByLevel)
{
    Stop(uPlacement);
    if (std::ranges::find(vecActions, EKind::MUSIC, &toolkit::SSoundAction::eKind) != vecActions.end())
    {
        // That new music ends the music before it is an assumption.
        StopMusic();
    }
    STrigger& trigger = m_vecTriggers.emplace_back();
    trigger.uPlacement = uPlacement;
    trigger.bByLevel = bByLevel;
    if (pVolume != nullptr)
    {
        trigger.volume = *pVolume;
    }
    for (toolkit::SSoundAction& action : vecActions)
    {
        const double dDelay = action.flDelay;
        const std::optional<SVector3> position = FindPosition(structure, action, uPlacement);
        trigger.vecParts.push_back({.action = std::move(action), .position = position, .dWait = dDelay});
    }
}

void CTriggerSounds::StopMusic()
{
    for (STrigger& trigger : m_vecTriggers)
    {
        for (SPart& part : trigger.vecParts)
        {
            if (part.action.eKind == EKind::MUSIC)
            {
                m_sounds.Stop(part.uSound);
                part.uSound = 0;
                part.bDone = true;
            }
        }
    }
}

bool CTriggerSounds::PlaySelected(const CWorldViewer& world)
{
    const std::optional<std::size_t> selected = world.GetSelectedPlacement();
    if (!selected || world.GetStructure() == nullptr)
    {
        LogWarning("Nothing is selected, select <name> does it");
        return false;
    }
    return Play(*world.GetStructure(), world.GetTriggers(), *selected, world.GetSelectedVolume());
}

void CTriggerSounds::Update(const SVector3& listener, double dSeconds)
{
    for (STrigger& trigger : m_vecTriggers)
    {
        // Several lines of speech in a trigger are a conversation, most of them
        // without a wait between them. That each waits for the one before is an
        // assumption.
        bool bSpeaking = false;
        for (SPart& part : trigger.vecParts)
        {
            if (part.bDone)
            {
                continue;
            }
            if (Fades(trigger, part))
            {
                part.flVolume = GetAmbientVolume(GetEdgeShare(*trigger.volume, listener),
                                                 part.action.fullVolumeShare.value_or(1.0F));
                m_sounds.SetVolume(part.uSound, part.flVolume * part.flLoudness);
            }
            if (part.uSound != 0 && !m_sounds.IsPlaying(part.uSound))
            {
                EndSound(part);
            }
            else if (part.uSound == 0)
            {
                part.dWait -= dSeconds;
            }
            const bool bSpeech = part.action.eKind == EKind::SPEECH;
            if (!part.bDone && part.uSound == 0 && part.dWait <= 0.0 && !(bSpeech && bSpeaking))
            {
                StartSound(part, trigger.bByLevel);
            }
            bSpeaking = bSpeaking || (bSpeech && !part.bDone);
        }
    }
    std::erase_if(m_vecTriggers,
                  [](const STrigger& trigger) { return std::ranges::all_of(trigger.vecParts, &SPart::bDone); });
}

bool CTriggerSounds::Fades(const STrigger& trigger, const SPart& part)
{
    // Without MaxVolDistance a looped sound keeps its volume up to the edge and
    // is silent outside. The others mostly play once in a volume of a few meters;
    // that they go on outside is an assumption.
    return part.action.eKind == EKind::AMBIENT && trigger.volume &&
           (part.action.fullVolumeShare || part.action.bLooped);
}

void CTriggerSounds::StartSound(SPart& part, bool bByLevel)
{
    std::vector<std::string>& vecSounds = part.action.vecSounds;
    // That the game chooses between the two by chance is an assumption.
    const float flShare = std::uniform_real_distribution<float>(0.0F, 1.0F)(m_random);
    float flDecibels = std::lerp(part.action.flMinVolume, part.action.flMaxVolume, flShare);
    if (part.action.eKind == EKind::AT_OBJECT)
    {
        flDecibels += OBJECT_VOLUME;
    }
    part.flLoudness = FromDecibels(flDecibels);
    while (!vecSounds.empty())
    {
        // By chance: whether the game goes through a sequence in its order is
        // not known.
        std::uniform_int_distribution<std::size_t> choice(0, vecSounds.size() - 1);
        const auto sound = vecSounds.begin() + static_cast<std::ptrdiff_t>(choice(m_random));
        part.uSound = m_sounds.Play(*sound, {.position = part.position,
                                             .flAttenuation = part.action.flAttenuation,
                                             .strArchive = FindArchive(part.action.eKind),
                                             .flVolume = part.flVolume * part.flLoudness,
                                             .bLooped = part.action.bLooped,
                                             .bByLevel = bByLevel});
        if (part.uSound != 0)
        {
            return;
        }
        // It would fail again.
        vecSounds.erase(sound);
    }
    part.bDone = true;
}

void CTriggerSounds::EndSound(SPart& part)
{
    part.uSound = 0;
    part.bDone = !part.action.bSequence;
    if (!part.bDone)
    {
        // That the pause begins at the end of the sound is an assumption.
        const float flShare = std::uniform_real_distribution<float>(0.0F, 1.0F)(m_random);
        part.dWait = std::lerp(part.action.flMinPause, part.action.flMaxPause, flShare);
    }
}

bool CTriggerSounds::IsPlaying(std::size_t uPlacement) const
{
    return std::ranges::find(m_vecTriggers, uPlacement, &STrigger::uPlacement) != m_vecTriggers.end();
}

std::optional<float> CTriggerSounds::GetVolume(std::size_t uPlacement) const
{
    const auto trigger = std::ranges::find(m_vecTriggers, uPlacement, &STrigger::uPlacement);
    if (trigger == m_vecTriggers.end())
    {
        return std::nullopt;
    }
    const auto part = std::ranges::find_if(trigger->vecParts, [&trigger](const SPart& candidate)
                                           { return !candidate.bDone && Fades(*trigger, candidate); });
    return part != trigger->vecParts.end() ? std::optional(part->flVolume) : std::nullopt;
}

void CTriggerSounds::Stop(std::size_t uPlacement)
{
    const auto trigger = std::ranges::find(m_vecTriggers, uPlacement, &STrigger::uPlacement);
    if (trigger == m_vecTriggers.end())
    {
        return;
    }
    for (const SPart& part : trigger->vecParts)
    {
        m_sounds.Stop(part.uSound);
    }
    m_vecTriggers.erase(trigger);
}

void CTriggerSounds::StopAll()
{
    while (!m_vecTriggers.empty())
    {
        Stop(m_vecTriggers.back().uPlacement);
    }
}

} // namespace amber
