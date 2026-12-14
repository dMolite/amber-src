/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_player.hpp
 * Purpose: Plays one sound at a time on the default audio device through
 *          SDL3.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

struct SDL_AudioStream;

namespace amber
{

// The names of the sound outputs of the system, as SetOutput takes them.
// Empty if SDL audio is not initialized.
std::vector<std::string> ListSoundOutputs();

class CSoundPlayer
{
public:
    CSoundPlayer() = default;
    ~CSoundPlayer();

    CSoundPlayer(const CSoundPlayer&) = delete;
    CSoundPlayer& operator=(const CSoundPlayer&) = delete;
    CSoundPlayer(CSoundPlayer&&) = delete;
    CSoundPlayer& operator=(CSoundPlayer&&) = delete;

    // Plays 16 bit samples, the channels interleaved, from the start; what
    // plays stops. SDL audio must be initialized and SDL converts to the format
    // of the device. Returns false and logs the reason.
    bool Play(std::span<const std::int16_t> samples, std::uint32_t uSampleRate, std::uint32_t uChannels);

    // Continues the sound that plays at dSeconds from its start, limited to its
    // length. Returns false if nothing plays.
    bool Seek(double dSeconds);

    // Safe to call when nothing plays. Must happen before SDL_Quit.
    void Stop();

    // The output by its name; empty or a name that is not connected means
    // the default output of the system. What plays goes on at the new output.
    void SetOutput(const std::string& strName);

    // From 0 to 1, also for what plays.
    void SetVolume(float flVolume);

    // True until the device has taken all samples.
    bool IsPlaying() const;

    // Seconds from the start of the sound to what the device takes next.
    double GetPosition() const;

    double GetLength() const
    {
        return m_dLength;
    }

private:
    // Opens the stream on the chosen output and starts it at uFirstFrame.
    bool Start(std::size_t uFirstFrame);
    // Gives the samples from uFirstFrame on to the stream.
    bool QueueFrom(std::size_t uFirstFrame);
    void CloseStream();

    SDL_AudioStream* m_pStream = nullptr;
    // A copy, so that seeking can give them again.
    std::vector<std::int16_t> m_vecSamples;
    std::uint32_t m_uSampleRate = 0;
    std::uint32_t m_uChannels = 0;
    double m_dLength = 0.0;
    std::string m_strOutput;
    float m_flVolume = 1.0F;
};

} // namespace amber
