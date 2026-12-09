/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_player.cpp
 * Purpose: Playback of sounds through an SDL3 audio stream, see
 *          sound_player.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/sound_player.hpp"

#include "core/log.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace amber
{

CSoundPlayer::~CSoundPlayer()
{
    Stop();
}

bool CSoundPlayer::Play(std::span<const std::int16_t> samples, std::uint32_t uSampleRate, std::uint32_t uChannels)
{
    Stop();
    const std::size_t uBytes = samples.size_bytes();
    if (uBytes > static_cast<std::size_t>(std::numeric_limits<int>::max()) || uSampleRate == 0 || uChannels == 0)
    {
        LogError("Cannot play a sound of {} bytes, {} Hz, {} channels", uBytes, uSampleRate, uChannels);
        return false;
    }
    const SDL_AudioSpec spec{SDL_AUDIO_S16LE, static_cast<int>(uChannels), static_cast<int>(uSampleRate)};
    // The stream comes with its own device, which starts paused.
    m_pStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (m_pStream == nullptr)
    {
        LogError("Cannot open the audio device: {}", SDL_GetError());
        return false;
    }
    m_vecSamples.assign(samples.begin(), samples.end());
    m_uSampleRate = uSampleRate;
    m_uChannels = uChannels;
    const std::size_t uFrames = samples.size() / uChannels;
    m_dLength = static_cast<double>(uFrames) / static_cast<double>(uSampleRate);
    if (!QueueFrom(0) || !SDL_ResumeAudioStreamDevice(m_pStream))
    {
        LogError("Cannot play the sound: {}", SDL_GetError());
        Stop();
        return false;
    }
    return true;
}

bool CSoundPlayer::QueueFrom(std::size_t uFirstFrame)
{
    const std::size_t uFirstSample = std::min(uFirstFrame * m_uChannels, m_vecSamples.size());
    const std::span<const std::int16_t> rest = std::span<const std::int16_t>(m_vecSamples).subspan(uFirstSample);
    // Play checked that the whole sound fits into an int.
    return SDL_ClearAudioStream(m_pStream) &&
           SDL_PutAudioStreamData(m_pStream, rest.data(), static_cast<int>(rest.size_bytes())) &&
           SDL_FlushAudioStream(m_pStream);
}

bool CSoundPlayer::Seek(double dSeconds)
{
    if (m_pStream == nullptr)
    {
        return false;
    }
    const double dFrames = std::clamp(dSeconds, 0.0, m_dLength) * static_cast<double>(m_uSampleRate);
    if (!QueueFrom(static_cast<std::size_t>(std::floor(dFrames))))
    {
        LogError("Cannot seek in the sound: {}", SDL_GetError());
        return false;
    }
    return true;
}

void CSoundPlayer::Stop()
{
    if (m_pStream != nullptr)
    {
        // Closes the device of the stream as well.
        SDL_DestroyAudioStream(m_pStream);
        m_pStream = nullptr;
    }
    m_vecSamples.clear();
    m_dLength = 0.0;
}

bool CSoundPlayer::IsPlaying() const
{
    return m_pStream != nullptr && SDL_GetAudioStreamQueued(m_pStream) > 0;
}

double CSoundPlayer::GetPosition() const
{
    if (m_pStream == nullptr || m_uSampleRate == 0)
    {
        return 0.0;
    }
    // The stream holds what follows the position, up to the end of the sound.
    const std::size_t uTotalBytes = m_vecSamples.size() * sizeof(std::int16_t);
    const auto uQueued = static_cast<std::size_t>(std::max(SDL_GetAudioStreamQueued(m_pStream), 0));
    const std::size_t uPlayedFrames =
        (uTotalBytes - std::min(uTotalBytes, uQueued)) / sizeof(std::int16_t) / m_uChannels;
    return static_cast<double>(uPlayedFrames) / static_cast<double>(m_uSampleRate);
}

} // namespace amber
