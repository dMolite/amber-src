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
#include <span>

namespace amber
{

std::vector<std::string> ListSoundOutputs()
{
    std::vector<std::string> vecNames;
    int iCount = 0;
    SDL_AudioDeviceID* pDevices = SDL_GetAudioPlaybackDevices(&iCount);
    if (pDevices == nullptr)
    {
        return vecNames;
    }
    for (const SDL_AudioDeviceID uId : std::span<const SDL_AudioDeviceID>(pDevices, static_cast<std::size_t>(iCount)))
    {
        if (const char* szName = SDL_GetAudioDeviceName(uId))
        {
            vecNames.emplace_back(szName);
        }
    }
    SDL_free(pDevices);
    return vecNames;
}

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
    m_vecSamples.assign(samples.begin(), samples.end());
    m_uSampleRate = uSampleRate;
    m_uChannels = uChannels;
    const std::size_t uFrames = samples.size() / uChannels;
    m_dLength = static_cast<double>(uFrames) / static_cast<double>(uSampleRate);
    if (!Start(0))
    {
        Stop();
        return false;
    }
    return true;
}

bool CSoundPlayer::Start(std::size_t uFirstFrame)
{
    SDL_AudioDeviceID uDevice = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;
    if (!m_strOutput.empty())
    {
        int iCount = 0;
        SDL_AudioDeviceID* pDevices = SDL_GetAudioPlaybackDevices(&iCount);
        const std::span<const SDL_AudioDeviceID> devices(pDevices,
                                                         pDevices == nullptr ? 0 : static_cast<std::size_t>(iCount));
        const auto it = std::ranges::find_if(devices,
                                             [this](SDL_AudioDeviceID uId)
                                             {
                                                 const char* szName = SDL_GetAudioDeviceName(uId);
                                                 return szName != nullptr && m_strOutput == szName;
                                             });
        if (it != devices.end())
        {
            uDevice = *it;
        }
        else
        {
            LogWarning("Sound output '{}' is not connected, using the default output", m_strOutput);
        }
        SDL_free(pDevices);
    }
    const SDL_AudioSpec spec{SDL_AUDIO_S16LE, static_cast<int>(m_uChannels), static_cast<int>(m_uSampleRate)};
    // The stream comes with its own device, which starts paused.
    m_pStream = SDL_OpenAudioDeviceStream(uDevice, &spec, nullptr, nullptr);
    if (m_pStream == nullptr)
    {
        LogError("Cannot open the audio device: {}", SDL_GetError());
        return false;
    }
    if (!SDL_SetAudioStreamGain(m_pStream, m_flVolume) || !QueueFrom(uFirstFrame) ||
        !SDL_ResumeAudioStreamDevice(m_pStream))
    {
        LogError("Cannot play the sound: {}", SDL_GetError());
        CloseStream();
        return false;
    }
    return true;
}

void CSoundPlayer::SetOutput(const std::string& strName)
{
    if (strName == m_strOutput)
    {
        return;
    }
    m_strOutput = strName;
    LogInfo("Sound output: {}", strName.empty() ? "default of the system" : strName);
    if (m_pStream == nullptr)
    {
        return;
    }
    // Goes on where it was, at the new output.
    const auto uFrame = static_cast<std::size_t>(std::floor(GetPosition() * static_cast<double>(m_uSampleRate)));
    CloseStream();
    if (!Start(uFrame))
    {
        Stop();
    }
}

void CSoundPlayer::SetVolume(float flVolume)
{
    m_flVolume = std::clamp(flVolume, 0.0F, 1.0F);
    if (m_pStream != nullptr && !SDL_SetAudioStreamGain(m_pStream, m_flVolume))
    {
        LogWarning("Cannot set the volume: {}", SDL_GetError());
    }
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

void CSoundPlayer::CloseStream()
{
    if (m_pStream != nullptr)
    {
        // Closes the device of the stream as well.
        SDL_DestroyAudioStream(m_pStream);
        m_pStream = nullptr;
    }
}

void CSoundPlayer::Stop()
{
    CloseStream();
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
