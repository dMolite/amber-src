/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_buffer.cpp
 * Purpose: OpenAL buffer with the samples of a sound, see sound_buffer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "audio/sound_buffer.hpp"

#include "audio/openal.hpp"
#include "core/log.hpp"

#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

namespace amber
{

namespace
{

constexpr std::size_t SIDES = 2;

std::vector<std::int16_t> CopyToBothSides(std::span<const std::int16_t> samples)
{
    std::vector<std::int16_t> vecBothSides;
    vecBothSides.reserve(samples.size() * SIDES);
    for (const std::int16_t nSample : samples)
    {
        vecBothSides.insert(vecBothSides.end(), SIDES, nSample);
    }
    return vecBothSides;
}

std::vector<std::int16_t> MixSides(std::span<const std::int16_t> samples)
{
    std::vector<std::int16_t> vecMixed;
    vecMixed.reserve(samples.size() / SIDES);
    for (std::size_t i = 0; i + 1 < samples.size(); i += SIDES)
    {
        vecMixed.push_back(static_cast<std::int16_t>((samples[i] + samples[i + 1]) / 2));
    }
    return vecMixed;
}

} // namespace

static_assert(std::is_same_v<ALuint, std::uint32_t>, "OpenAL names are 32-bit unsigned integers");

void DeleteAlBuffer(std::uint32_t uName)
{
    alDeleteBuffers(1, &uName);
    LogAlError("release a sound");
}

bool CSoundBuffer::Load(std::span<const std::int16_t> samples, std::uint32_t uSampleRate, std::uint32_t uChannels,
                        ESoundUse eUse)
{
    Reset();
    constexpr auto MAX_SIZE = static_cast<std::size_t>(std::numeric_limits<ALsizei>::max());
    if (samples.empty() || samples.size_bytes() > MAX_SIZE / SIDES || uSampleRate == 0 || uSampleRate > MAX_SIZE ||
        uChannels == 0 || uChannels > SIDES || samples.size() % uChannels != 0)
    {
        LogError("Cannot load a sound of {} bytes, {} Hz, {} channels", samples.size_bytes(), uSampleRate, uChannels);
        return false;
    }
    const std::size_t uFrames = samples.size() / uChannels;
    const std::uint32_t uWanted = eUse == ESoundUse::IN_SPACE ? 1 : 2;
    std::vector<std::int16_t> vecConverted;
    if (uChannels != uWanted)
    {
        vecConverted = uWanted == 1 ? MixSides(samples) : CopyToBothSides(samples);
        samples = vecConverted;
    }
    ALuint uName = 0;
    alGenBuffers(1, &uName);
    CObjectName<&DeleteAlBuffer> name(uName);
    alBufferData(uName, uWanted == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16, samples.data(),
                 static_cast<ALsizei>(samples.size_bytes()), static_cast<ALsizei>(uSampleRate));
    if (!LogAlError("load a sound"))
    {
        return false;
    }
    m_name = std::move(name);
    m_eUse = eUse;
    m_dLength = static_cast<double>(uFrames) / static_cast<double>(uSampleRate);
    return true;
}

void CSoundBuffer::Reset()
{
    m_name.Reset();
    m_dLength = 0.0;
    m_eUse = ESoundUse::FLAT;
}

} // namespace amber
