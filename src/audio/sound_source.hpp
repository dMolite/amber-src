/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_source.hpp
 * Purpose: Plays one sound at a time, flat or at a place in the world.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "audio/sound_space.hpp"
#include "core/object_name.hpp"
#include "math/vector.hpp"

#include <cstdint>
#include <optional>

namespace amber
{

class CSoundBuffer;

void DeleteAlSource(std::uint32_t uName);
void DeleteAlFilter(std::uint32_t uName);

// Needs an open CAudioDevice and must be gone before it closes.
class CSoundSource
{
public:
    // Plays a flat sound from its start; what played stops. The buffer must
    // stay until Stop. Returns false and logs the reason.
    bool Play(const CSoundBuffer& buffer);

    // The same for a sound in space, at this place in the world. Only such a
    // sound has reverb, as in the original game. It loses its
    // direction close to the listener of CAudioDevice, and gets quieter with the
    // distance: its volume is 3 m / (flAttenuation * distance), but at most the
    // full one. With an attenuation of 0 it is the same everywhere.
    // space: see UpdateSpace.
    bool PlayAt(const CSoundBuffer& buffer, const SVector3& position, float flAttenuation = 1.0F,
                const SSoundSpace& space = {});

    // To be called once per frame, after the listener has moved, with what
    // CAudioDevice::GetSpace returns: connects a sound in space to the reverb
    // and sets, with the original panning, how loud each side is; without it,
    // OpenAL does that on its own. Does nothing for a flat sound.
    void UpdateSpace(const SSoundSpace& space);

    // From 0 to 1, for what plays and all sounds after it. Returns false and
    // logs the reason.
    bool SetVolume(float flVolume);

    // Whether what plays and all sounds after it start over at their end.
    // Returns false and logs the reason.
    bool SetLooped(bool bLooped);

    // Safe to call when nothing plays. Lets go of the buffer.
    void Stop();

    // Goes on at dSeconds from the start of the sound; at or after its end the
    // sound is over. Returns false if nothing plays.
    bool Seek(double dSeconds);

    // False once the sound is over.
    bool IsPlaying() const;

    // Seconds from the start of the sound, 0 if nothing plays.
    double GetPosition() const;

    // How loud it arrives at the listener of CAudioDevice, from 0 to 1: its
    // volume and, for a sound in space, the distance. Neither the share between
    // the sides nor the volume of the device nor the reverb counts.
    float GetHeardVolume() const;

private:
    // The part of its volume that the distance leaves, from 0 to 1.
    float GetDistanceVolume(float flDistance) const;
    // Creates the source if there is none yet.
    bool Create();
    // What Play and PlayAt share, for a buffer of the right kind.
    bool Start(const CSoundBuffer& buffer);
    // Lets OpenAL place the sound, as it does with a new source.
    void ResetPanning();
    // Sends the sound to the effect slot, 0 for none.
    void ConnectReverb(std::uint32_t uSlot);
    // Hands the volumes to OpenAL.
    void ApplyVolume();

    CObjectName<&DeleteAlSource> m_name;
    // Makes only what comes directly from the sound quieter, not its reverb.
    CObjectName<&DeleteAlFilter> m_filter;
    // Of the sound given to Play, in seconds.
    double m_dLength = 0.0;
    // Of the sound given to PlayAt; nothing for a flat one.
    std::optional<SVector3> m_position;
    float m_flVolume = 1.0F;
    // Up to where it has its full volume.
    float m_flFullDistance = 0.0F;
    // With the panning of the original game: how loud the louder side is because
    // of the place of the sound.
    float m_flPlaceVolume = 1.0F;
    // With the panning of the original game: how much of the sound becomes
    // reverb, never less than m_flPlaceVolume.
    float m_flReverbVolume = 1.0F;
    bool m_bOriginalPanning = false;
    std::uint32_t m_uReverbSlot = 0;
};

} // namespace amber
