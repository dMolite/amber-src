/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio_device.hpp
 * Purpose: The sound output of a program: one OpenAL device with its context.
 *          OpenAL is used only inside src/audio.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "audio/reverb.hpp"
#include "audio/sound_space.hpp"
#include "math/vector.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

struct ALCcontext;
struct ALCdevice;

namespace amber
{

// The names of the sound outputs of the system, as CAudioDevice takes them.
std::vector<std::string> ListAudioOutputs();

// Only one can be open at a time: the sounds and sources belong to the one
// that is.
class CAudioDevice
{
public:
    CAudioDevice() = default;
    ~CAudioDevice();

    CAudioDevice(const CAudioDevice&) = delete;
    CAudioDevice& operator=(const CAudioDevice&) = delete;
    CAudioDevice(CAudioDevice&&) = delete;
    CAudioDevice& operator=(CAudioDevice&&) = delete;

    // Opens the output chosen with SetOutput. Returns false and logs the reason.
    bool Open();

    // Opens a device in stereo without a sound card, whose sound Render
    // returns, for tests.
    bool OpenLoopback(std::uint32_t uSampleRate);

    // Safe to call when closed. Every CSoundBuffer and CSoundSource must be
    // gone before.
    void Close();

    bool IsOpen() const
    {
        return m_pContext != nullptr;
    }

    // Whether what plays can be heard: open, and the output is not gone.
    bool HasOutput() const
    {
        return IsOpen() && !m_bLost;
    }

    // The output by its name; empty or a name that is not connected means the
    // default output of the system. What plays goes on at the new output. Kept
    // while closed. Returns false and logs the reason if the output stays.
    bool SetOutput(const std::string& strOutput);

    // To be called once per frame. Moves to another output when the system
    // changes its default output, when the one in use is gone and when the one
    // chosen with SetOutput is back. What plays goes on there; while there is
    // no output at all, it waits. If Open found no output, opens the first that
    // is connected later.
    void Update();

    // While paused nothing is heard, and all that plays goes on afterwards where
    // it was. Kept while closed; a loopback device plays on.
    void SetPaused(bool bPaused);

    // From 0 to 1, for everything that plays. Kept while closed.
    void SetVolume(float flVolume);

    // Whether sounds in space are to be shared between left and right as in the
    // original game, where in front and behind sound the same. Otherwise OpenAL
    // does it, which makes sounds behind the listener quieter. Kept while closed.
    void SetOriginalPanning(bool bOriginalPanning)
    {
        m_bOriginalPanning = bOriginalPanning;
    }

    // The reverb of all sounds in space; it changes at once. Kept while closed.
    void SetReverb(const SReverb& reverb);

    // Whether the reverb is heard. Kept while closed.
    void SetReverbEnabled(bool bEnabled);

    // How the sounds in space are to be played now, for CSoundSource. Only
    // stereo has the original panning: with more speakers, OpenAL places the
    // sounds better.
    SSoundSpace GetSpace() const;

    // Where the sounds in space are heard from, in the world of the game with z
    // up. forward must not point straight up or down. To be called once per
    // frame; does nothing while closed.
    void SetListener(const SVector3& position, const SVector3& forward);

    // The next uFrames frames of a loopback device, left and right in turn.
    std::vector<std::int16_t> Render(std::size_t uFrames);

    // The output that is in use and its sample rate, for people to read;
    // empty while closed.
    std::string DescribeOutput() const;
    // The version of the library; empty while closed.
    std::string GetVersion() const;

private:
    bool OpenOutput(const std::vector<std::string>& vecNames);
    // Creates the context of m_pDevice, or closes it again.
    bool CreateContext(std::span<const int> attributes);
    bool HasOriginalPanning() const;
    void ApplyReverb();
    void ApplyPause();
    // Lets the system report changes of its outputs in m_bOutputsChanged.
    void WatchOutputs();
    // Moves to the output with this name of OpenAL, empty for the default one.
    // Returns false if it does not play there.
    bool Reopen(const std::string& strName);
    bool IsConnected() const;

    ALCdevice* m_pDevice = nullptr;
    ALCcontext* m_pContext = nullptr;
    std::string m_strOutput;
    float m_flVolume = 1.0F;
    bool m_bPaused = false;
    bool m_bOriginalPanning = true;
    SReverb m_reverb;
    bool m_bReverbEnabled = true;
    CReverb m_reverbEffect;

    // Set by a thread of OpenAL.
    std::atomic<bool> m_bOutputsChanged = false;
    // The output in use is gone and no other one is open yet.
    bool m_bLost = false;
    // Open failed with these outputs; it can work once there are others.
    bool m_bOpenFailed = false;
    std::vector<std::string> m_vecFailedNames;
    std::chrono::steady_clock::time_point m_nextTry;
};

} // namespace amber
