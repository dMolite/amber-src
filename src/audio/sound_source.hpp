/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_source.hpp
 * Purpose: Plays one sound at a time, flat or at a place in the world.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/object_name.hpp"
#include "math/vector.hpp"

#include <cstdint>

namespace amber
{

class CSoundBuffer;

void DeleteAlSource(std::uint32_t uName);

// Needs an open CAudioDevice and must be gone before it closes.
class CSoundSource
{
public:
    // Plays a flat sound from its start; what played stops. The buffer must
    // stay until Stop. Returns false and logs the reason.
    bool Play(const CSoundBuffer& buffer);

    // The same for a sound in space, at this place in the world. It loses its
    // direction close to the listener of CAudioDevice, and has its full volume up
    // to a distance of 3 m. Beyond, flAttenuation says how fast it gets quieter:
    // 3 / (3 + flAttenuation * (distance - 3)), so not at all with 0.
    bool PlayAt(const CSoundBuffer& buffer, const SVector3& position, float flAttenuation = 1.0F);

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

private:
    // Creates the source if there is none yet.
    bool Create();
    // What Play and PlayAt share, for a buffer of the right kind.
    bool Start(const CSoundBuffer& buffer);

    CObjectName<&DeleteAlSource> m_name;
    // Of the sound given to Play, in seconds.
    double m_dLength = 0.0;
};

} // namespace amber
