/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_sounds.hpp
 * Purpose: Plays the sounds of triggers the way the game does: which follow
 *          each other, where they come from and how loud they are.
 * Source:  Our own tests of the game, see docs/formats/triggers.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "engine/level_sounds.hpp"
#include "math/vector.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "world/trigger_volume.hpp"

#include <cstddef>
#include <optional>
#include <random>
#include <vector>

namespace amber
{

class CWorldViewer;

// How loud an ambient sound is, from 0 to 1, at a share of the way from the
// center of the volume to its edge, see GetEdgeShare: full up to flFullShare,
// silent from the edge on.
float GetAmbientVolume(float flShare, float flFullShare);

// When a trigger fires is not decided here, see CLevelTriggers.
class CTriggerSounds
{
public:
    // sounds must outlive this object.
    explicit CTriggerSounds(CLevelSounds& sounds) : m_sounds(sounds)
    {
    }

    // Plays the sounds of the trigger at uPlacement of structure as if it fired;
    // if it plays already, it starts over. pVolume is where the trigger reacts,
    // nullptr for none. Returns false and logs the reason.
    bool Play(const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
              std::size_t uPlacement, const STriggerVolume* pVolume);

    // The same for a trigger that fires in the level: one without sounds is no
    // failure, and nothing plays without an output. Ambient sounds that go on
    // until they are stopped do not start over; that is an assumption.
    void Fire(const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
              std::size_t uPlacement, const STriggerVolume* pVolume);

    // The same as Play for the trigger selected in the level.
    bool PlaySelected(const CWorldViewer& world);

    // To be called once per frame after CLevelSounds::Update, with the place of
    // the listener: starts the sounds whose time has come and fades the others.
    void Update(const SVector3& listener, double dSeconds);

    // Whether the trigger plays or waits for its next sound.
    bool IsPlaying(std::size_t uPlacement) const;

    // How loud its ambient sound is at the listener, from 0 to 1; nothing if it
    // does not play one that fades.
    std::optional<float> GetVolume(std::size_t uPlacement) const;

    void Stop(std::size_t uPlacement);
    void StopAll();

private:
    // One action of a trigger that plays.
    struct SPart
    {
        toolkit::SSoundAction action;
        // Nothing for a flat sound.
        std::optional<SVector3> position;
        // Until the next sound.
        double dWait = 0.0;
        CLevelSounds::SoundId uSound = 0;
        // By the place of the listener.
        float flVolume = 1.0F;
        // Of the sound that plays, by the properties of the action.
        float flLoudness = 1.0F;
        bool bDone = false;
    };

    struct STrigger
    {
        std::size_t uPlacement = 0;
        std::optional<STriggerVolume> volume;
        std::vector<SPart> vecParts;
        // Fired in the level, not played on request.
        bool bByLevel = false;
    };

    void Start(const toolkit::SLevelStructure& structure, std::vector<toolkit::SSoundAction> vecActions,
               std::size_t uPlacement, const STriggerVolume* pVolume, bool bByLevel);
    // Ends the music of all triggers.
    void StopMusic();

    static bool Fades(const STrigger& trigger, const SPart& part);
    // Starts the next sound of the part.
    void StartSound(SPart& part, bool bByLevel);
    // Of the part whose sound has just ended.
    void EndSound(SPart& part);

    CLevelSounds& m_sounds;
    std::vector<STrigger> m_vecTriggers;
    std::mt19937 m_random{std::random_device{}()};
};

} // namespace amber
