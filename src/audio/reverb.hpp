/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    reverb.hpp
 * Purpose: The reverb of the room around the listener.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/object_name.hpp"

#include <cstdint>
#include <optional>

namespace amber
{

// As the original game gives it to EAX 1. The default is no reverb.
struct SReverb
{
    // The number of a room of EAX, from 0 to 25, which stands for everything
    // that the other values do not say.
    std::int32_t iEnvironment = 0;
    // From 0 to 1; there is no reverb with 0. Without a value the volume of the
    // room itself counts.
    std::optional<float> flVolume = 0.0F;
    // The seconds in which the reverb falls by 60 dB.
    float flDecay = 0.1F;
    // The decay of high notes as a part of flDecay, up to 2.
    float flDamping = 0.0F;

    bool operator==(const SReverb&) const = default;
};

// What OpenAL calculates with: reverb falls to this part, by 60 dB, in its
// decay time, and the sound is so fast, in meters per second.
inline constexpr float REVERB_FALL = 0.001F;
inline constexpr float REVERB_SPEED_OF_SOUND = 343.3F;

void DeleteAlEffect(std::uint32_t uName);
void DeleteAlEffectSlot(std::uint32_t uName);

// Turns what the sources send to it into reverb. For CAudioDevice, which must
// not close before Release.
class CReverb
{
public:
    // Creates it for the context in use, silent. Returns false and logs the
    // reason.
    bool Create();
    void Release();

    // Changes at once. Does nothing before Create.
    void Set(const SReverb& reverb);

    // The effect slot of OpenAL for the sources, 0 while there is no reverb.
    std::uint32_t GetSlot() const
    {
        return m_bAudible ? m_slot.Get() : 0;
    }

private:
    CObjectName<&DeleteAlEffect> m_effect;
    CObjectName<&DeleteAlEffectSlot> m_slot;
    bool m_bAudible = false;
};

} // namespace amber
