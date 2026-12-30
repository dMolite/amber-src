/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    reverb.cpp
 * Purpose: OpenAL effect for the reverb, see reverb.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/reverb.hpp"

#include "audio/openal.hpp"

#include <AL/efx-presets.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace amber
{

namespace
{

// The rooms of EAX by their number, as the headers of OpenAL describe them.
constexpr std::array<EFXEAXREVERBPROPERTIES, 26> ROOMS{{
    EFX_REVERB_PRESET_GENERIC,    EFX_REVERB_PRESET_PADDEDCELL,    EFX_REVERB_PRESET_ROOM,
    EFX_REVERB_PRESET_BATHROOM,   EFX_REVERB_PRESET_LIVINGROOM,    EFX_REVERB_PRESET_STONEROOM,
    EFX_REVERB_PRESET_AUDITORIUM, EFX_REVERB_PRESET_CONCERTHALL,   EFX_REVERB_PRESET_CAVE,
    EFX_REVERB_PRESET_ARENA,      EFX_REVERB_PRESET_HANGAR,        EFX_REVERB_PRESET_CARPETEDHALLWAY,
    EFX_REVERB_PRESET_HALLWAY,    EFX_REVERB_PRESET_STONECORRIDOR, EFX_REVERB_PRESET_ALLEY,
    EFX_REVERB_PRESET_FOREST,     EFX_REVERB_PRESET_CITY,          EFX_REVERB_PRESET_MOUNTAINS,
    EFX_REVERB_PRESET_QUARRY,     EFX_REVERB_PRESET_PLAIN,         EFX_REVERB_PRESET_PARKINGLOT,
    EFX_REVERB_PRESET_SEWERPIPE,  EFX_REVERB_PRESET_UNDERWATER,    EFX_REVERB_PRESET_DRUGGED,
    EFX_REVERB_PRESET_DIZZY,      EFX_REVERB_PRESET_PSYCHOTIC,
}};

bool IsAudible(const SReverb& reverb)
{
    return reverb.flVolume.value_or(1.0F) > 0.0F && std::cmp_greater_equal(reverb.iEnvironment, 0) &&
           std::cmp_less(reverb.iEnvironment, ROOMS.size());
}

// What the three values of EAX 1 stand for in the newer description of a room
// is our reading of their names.
EFXEAXREVERBPROPERTIES DescribeRoom(const SReverb& reverb)
{
    EFXEAXREVERBPROPERTIES room = ROOMS.at(static_cast<std::size_t>(reverb.iEnvironment));
    room.flLateReverbGain = std::min(reverb.flVolume.value_or(room.flLateReverbGain), 1.0F);
    room.flDecayTime = std::clamp(reverb.flDecay, AL_EAXREVERB_MIN_DECAY_TIME, AL_EAXREVERB_MAX_DECAY_TIME);
    room.flDecayHFRatio = std::clamp(reverb.flDamping, AL_EAXREVERB_MIN_DECAY_HFRATIO, AL_EAXREVERB_MAX_DECAY_HFRATIO);
    if (reverb.flDamping < AL_EAXREVERB_MIN_DECAY_HFRATIO)
    {
        // The levels have rooms whose high notes end sooner than this limit
        // allows, and with it they ring like metal. The air can take them away
        // as fast as needed: it leaves this part of them per meter.
        const float flHighDecay = std::max(reverb.flDecay * reverb.flDamping, AL_EAXREVERB_MIN_DECAY_TIME);
        room.flAirAbsorptionGainHF =
            std::clamp(std::pow(REVERB_FALL, 1.0F / (REVERB_SPEED_OF_SOUND * flHighDecay)),
                       AL_EAXREVERB_MIN_AIR_ABSORPTION_GAINHF, AL_EAXREVERB_MAX_AIR_ABSORPTION_GAINHF);
        room.iDecayHFLimit = AL_TRUE;
    }
    return room;
}

void SetEffect(std::uint32_t uEffect, const EFXEAXREVERBPROPERTIES& room)
{
    alEffectf(uEffect, AL_EAXREVERB_DENSITY, room.flDensity);
    alEffectf(uEffect, AL_EAXREVERB_DIFFUSION, room.flDiffusion);
    alEffectf(uEffect, AL_EAXREVERB_GAIN, room.flGain);
    alEffectf(uEffect, AL_EAXREVERB_GAINHF, room.flGainHF);
    alEffectf(uEffect, AL_EAXREVERB_GAINLF, room.flGainLF);
    alEffectf(uEffect, AL_EAXREVERB_DECAY_TIME, room.flDecayTime);
    alEffectf(uEffect, AL_EAXREVERB_DECAY_HFRATIO, room.flDecayHFRatio);
    alEffectf(uEffect, AL_EAXREVERB_DECAY_LFRATIO, room.flDecayLFRatio);
    alEffectf(uEffect, AL_EAXREVERB_REFLECTIONS_GAIN, room.flReflectionsGain);
    alEffectf(uEffect, AL_EAXREVERB_REFLECTIONS_DELAY, room.flReflectionsDelay);
    alEffectfv(uEffect, AL_EAXREVERB_REFLECTIONS_PAN, &room.flReflectionsPan[0]);
    alEffectf(uEffect, AL_EAXREVERB_LATE_REVERB_GAIN, room.flLateReverbGain);
    alEffectf(uEffect, AL_EAXREVERB_LATE_REVERB_DELAY, room.flLateReverbDelay);
    alEffectfv(uEffect, AL_EAXREVERB_LATE_REVERB_PAN, &room.flLateReverbPan[0]);
    alEffectf(uEffect, AL_EAXREVERB_ECHO_TIME, room.flEchoTime);
    alEffectf(uEffect, AL_EAXREVERB_ECHO_DEPTH, room.flEchoDepth);
    alEffectf(uEffect, AL_EAXREVERB_MODULATION_TIME, room.flModulationTime);
    alEffectf(uEffect, AL_EAXREVERB_MODULATION_DEPTH, room.flModulationDepth);
    alEffectf(uEffect, AL_EAXREVERB_AIR_ABSORPTION_GAINHF, room.flAirAbsorptionGainHF);
    alEffectf(uEffect, AL_EAXREVERB_HFREFERENCE, room.flHFReference);
    alEffectf(uEffect, AL_EAXREVERB_LFREFERENCE, room.flLFReference);
    alEffectf(uEffect, AL_EAXREVERB_ROOM_ROLLOFF_FACTOR, room.flRoomRolloffFactor);
    alEffecti(uEffect, AL_EAXREVERB_DECAY_HFLIMIT, room.iDecayHFLimit);
}

} // namespace

void DeleteAlEffect(std::uint32_t uName)
{
    alDeleteEffects(1, &uName);
    LogAlError("release the reverb");
}

void DeleteAlEffectSlot(std::uint32_t uName)
{
    alDeleteAuxiliaryEffectSlots(1, &uName);
    LogAlError("release the output of the reverb");
}

bool CReverb::Create()
{
    Release();
    ALuint uEffect = 0;
    alGenEffects(1, &uEffect);
    if (!LogAlError("create the reverb"))
    {
        return false;
    }
    m_effect = CObjectName<&DeleteAlEffect>(uEffect);
    ALuint uSlot = 0;
    alGenAuxiliaryEffectSlots(1, &uSlot);
    if (!LogAlError("create the output of the reverb"))
    {
        return false;
    }
    m_slot = CObjectName<&DeleteAlEffectSlot>(uSlot);
    alEffecti(uEffect, AL_EFFECT_TYPE, AL_EFFECT_EAXREVERB);
    if (!LogAlError("choose the reverb"))
    {
        Release();
        return false;
    }
    return true;
}

void CReverb::Release()
{
    m_bAudible = false;
    // The slot first, as it holds the effect.
    m_slot.Reset();
    m_effect.Reset();
}

void CReverb::Set(const SReverb& reverb)
{
    if (m_slot.Get() == 0)
    {
        return;
    }
    m_bAudible = IsAudible(reverb);
    if (m_bAudible)
    {
        SetEffect(m_effect.Get(), DescribeRoom(reverb));
    }
    // The slot takes a copy of the effect. Without one, also what still rings
    // ends.
    alAuxiliaryEffectSloti(m_slot.Get(), AL_EFFECTSLOT_EFFECT,
                           m_bAudible ? static_cast<ALint>(m_effect.Get()) : AL_EFFECT_NULL);
    LogAlError("change the reverb");
}

} // namespace amber
