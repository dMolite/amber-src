/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_triggers.hpp
 * Purpose: Lets the triggers of the open level fire while the camera moves
 *          through it, plays their sounds and shows their texts.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "world/trigger_states.hpp"

#include <string>

namespace amber
{

class CAudioDevice;
class CLevelSounds;
class CTriggerSounds;
class CTriggerTexts;
class CWorldViewer;

// Of the actions of the triggers only the sounds, the reverb and the texts are
// done so far.
class CLevelTriggers
{
public:
    // All must outlive this object.
    CLevelTriggers(CAudioDevice& audio, const CLevelSounds& levelSounds, CTriggerSounds& triggerSounds,
                   CTriggerTexts& triggerTexts)
        : m_audio(audio), m_levelSounds(levelSounds), m_triggerSounds(triggerSounds), m_triggerTexts(triggerTexts)
    {
    }

    // For the level that world shows, from the file at strLevelPath (UTF-8);
    // reads how often the triggers fire from the scene file beside it.
    void Open(const CWorldViewer& world, const std::string& strLevelPath);

    // Forgets the triggers of the level and ends its reverb and texts.
    void Close();

    // To be called once per frame with the level given to Open. The camera
    // counts as the eyes of the player, also while it flies. The level starts
    // once its sounds are read, so that none is missed.
    void Update(const CWorldViewer& world, double dSeconds);

    bool IsEnabled() const
    {
        return m_bEnabled;
    }

    // Switching off stops the sounds and texts of the triggers and the reverb;
    // switching on starts over.
    void SetEnabled(bool bEnabled);

    // Stops the sounds and texts of the triggers and the reverb and starts over,
    // as if the level had just begun.
    void Reset();

    const CTriggerStates& GetStates() const
    {
        return m_states;
    }

private:
    // Ends what the triggers have done.
    void Stop();

    CAudioDevice& m_audio;
    const CLevelSounds& m_levelSounds;
    CTriggerSounds& m_triggerSounds;
    CTriggerTexts& m_triggerTexts;
    CTriggerStates m_states;
    bool m_bEnabled = true;
};

} // namespace amber
