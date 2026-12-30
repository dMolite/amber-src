/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_list.cpp
 * Purpose: The rows of the list of sounds, see sound_list.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/sound_list.hpp"

#include "engine/trigger_sounds.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace amber
{

namespace
{

using EKind = toolkit::SSoundAction::EKind;

// In decibels. Whatever is quieter counts as silent; the edge of a volume
// is at -40.
constexpr float SILENCE = -60.0F;

struct SKind
{
    EKind eKind;
    const char* szName;
};

// In the order of the list.
constexpr std::array<SKind, 4> KINDS{{
    {EKind::SPEECH, "Speech"},
    {EKind::MUSIC, "Music"},
    {EKind::AT_OBJECT, "Object"},
    {EKind::AMBIENT, "Ambient"},
}};

// Fills in what is known of a sound that plays.
void Describe(SSoundRow& row, const SPlayingSound& playing)
{
    row.uSound = playing.uId;
    row.strSound = playing.strName;
    row.strTime =
        std::format("{:.1f} / {:.1f} s{}", playing.dPosition, playing.dLength, playing.bLooped ? ", loop" : "");
    const float flDecibels = 20.0F * std::log10(std::max(playing.flVolume, 1.0e-6F));
    row.bSilent = flDecibels < SILENCE;
    // Plus 0, so that nothing reads -0.
    row.strLevel = row.bSilent ? "silent" : std::format("{:.0f} dB", std::round(flDecibels) + 0.0F);
}

std::string DescribeWait(const STriggerSoundState& state)
{
    if (state.uLinesBefore > 0)
    {
        return std::format("after {} line{}", state.uLinesBefore, state.uLinesBefore == 1 ? "" : "s");
    }
    return std::format("in {:.1f} s", state.dWait);
}

} // namespace

std::vector<SSoundRow> GetSoundRows(const CLevelSounds& sounds, const CTriggerSounds& triggerSounds)
{
    std::vector<SPlayingSound> vecPlaying = sounds.GetPlaying();
    const std::vector<STriggerSoundState> vecStates = triggerSounds.GetStates();
    std::vector<SSoundRow> vecRows;
    for (const SKind& kind : KINDS)
    {
        for (const STriggerSoundState& state : vecStates)
        {
            if (state.eKind != kind.eKind)
            {
                continue;
            }
            SSoundRow& row = vecRows.emplace_back();
            row.szKind = kind.szName;
            row.placement = state.uPlacement;
            const auto playing = std::ranges::find(vecPlaying, state.uSound, &SPlayingSound::uId);
            if (playing != vecPlaying.end())
            {
                Describe(row, *playing);
                vecPlaying.erase(playing);
            }
            else
            {
                row.strSound = state.strNext;
                row.strTime = DescribeWait(state);
            }
        }
    }
    for (const SPlayingSound& playing : vecPlaying)
    {
        SSoundRow& row = vecRows.emplace_back();
        row.szKind = "Console";
        Describe(row, playing);
    }
    return vecRows;
}

} // namespace amber
