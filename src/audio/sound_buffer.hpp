/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_buffer.hpp
 * Purpose: The samples of one sound, held by OpenAL, for any number of sources.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/object_name.hpp"

#include <cstdint>
#include <span>

namespace amber
{

void DeleteAlBuffer(std::uint32_t uName);

// Needs an open CAudioDevice and must be gone before it closes. A source that
// plays it must stop before it is loaded again or destroyed.
class CSoundBuffer
{
public:
    // Copies 16 bit samples, the channels interleaved, 1 or 2 of them. A single
    // channel goes to both sides: OpenAL would take it for a point in front of
    // the listener and play it more quietly.
    // Returns false and logs the reason; then the buffer is empty.
    bool Load(std::span<const std::int16_t> samples, std::uint32_t uSampleRate, std::uint32_t uChannels);

    void Reset();

    // In seconds, 0 while empty.
    double GetLength() const
    {
        return m_dLength;
    }

    // For CSoundSource; 0 while empty.
    std::uint32_t GetName() const
    {
        return m_name.Get();
    }

private:
    CObjectName<&DeleteAlBuffer> m_name;
    double m_dLength = 0.0;
};

} // namespace amber
