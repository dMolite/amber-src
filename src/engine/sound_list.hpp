/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_list.hpp
 * Purpose: What plays in the level and what waits, as the rows of a list.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "engine/level_sounds.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

class CTriggerSounds;

struct SSoundRow
{
    const char* szKind = "";
    // Empty if it is not known yet which sound of a sequence comes next.
    std::string strSound;
    // The trigger, as a position in the level structure; nothing for a sound
    // that no trigger plays.
    std::optional<std::size_t> placement;
    // Where in the sound it is, or what it waits for.
    std::string strTime;
    // In decibels at the listener; empty while it waits.
    std::string strLevel;
    // It plays, but cannot be heard here.
    bool bSilent = false;
    // The sound that plays, 0 while it waits.
    CLevelSounds::SoundId uSound = 0;
};

// Speech first, in the order of its queue, then music, sounds at objects,
// ambient sounds and at last what no trigger plays.
std::vector<SSoundRow> GetSoundRows(const CLevelSounds& sounds, const CTriggerSounds& triggerSounds);

} // namespace amber
