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

enum class ESoundUse : std::uint8_t
{
    // As recorded, without a place, for CSoundSource::Play.
    FLAT,
    // At a place in the world, for CSoundSource::PlayAt.
    IN_SPACE,
};

// Needs an open CAudioDevice and must be gone before it closes. A source that
// plays it must stop before it is loaded again or destroyed.
class CSoundBuffer
{
public:
    // Copies 16 bit samples, the channels interleaved, 1 or 2 of them. OpenAL
    // gives a place only to a single channel: a flat sound with one goes to both
    // sides, or it would be played more quietly from a point in front of the
    // listener; of a sound in space with two the average is taken.
    // Returns false and logs the reason; then the buffer is empty.
    bool Load(std::span<const std::int16_t> samples, std::uint32_t uSampleRate, std::uint32_t uChannels,
              ESoundUse eUse = ESoundUse::FLAT);

    void Reset();

    // In seconds, 0 while empty.
    double GetLength() const
    {
        return m_dLength;
    }

    // As given to Load.
    ESoundUse GetUse() const
    {
        return m_eUse;
    }

    // For CSoundSource; 0 while empty.
    std::uint32_t GetName() const
    {
        return m_name.Get();
    }

private:
    CObjectName<&DeleteAlBuffer> m_name;
    double m_dLength = 0.0;
    ESoundUse m_eUse = ESoundUse::FLAT;
};

} // namespace amber
