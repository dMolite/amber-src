/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_source.hpp
 * Purpose: Plays one sound at a time, without a place in the room.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/object_name.hpp"

#include <cstdint>

namespace amber
{

class CSoundBuffer;

void DeleteAlSource(std::uint32_t uName);

// Needs an open CAudioDevice and must be gone before it closes.
class CSoundSource
{
public:
    // Plays the sound from its start; what played stops. The buffer must stay
    // until Stop. Returns false and logs the reason.
    bool Play(const CSoundBuffer& buffer);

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
    CObjectName<&DeleteAlSource> m_name;
    // Of the sound given to Play, in seconds.
    double m_dLength = 0.0;
};

} // namespace amber
