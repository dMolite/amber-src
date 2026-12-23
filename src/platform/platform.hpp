/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    platform.hpp
 * Purpose: Starts SDL with the subsystems a program needs, opens its window
 *          and its sound output; stops all again in the right order.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "audio/audio_device.hpp"
#include "platform/window.hpp"

#include <SDL3/SDL.h>

#include <string>

namespace amber
{

class CConfig;

// What a program starts besides video.
struct SPlatformSettings
{
    std::string strTitle;
    // The engine reads gamepads; the tools do not.
    bool bGamepads = false;
    // Optional: without it the program runs on, only silent.
    bool bAudio = false;
};

class CPlatform
{
public:
    CPlatform() = default;
    ~CPlatform();

    CPlatform(const CPlatform&) = delete;
    CPlatform& operator=(const CPlatform&) = delete;

    // Starts SDL and opens the window with the flags the renderer asks for
    // (CRenderContext::PrepareWindow). Returns false and logs the reason.
    bool Start(const CConfig& config, const SPlatformSettings& settings, SDL_WindowFlags uRendererFlags);

    // Closes the window and stops SDL. Safe to call repeatedly. Must happen
    // after the render context and every other SDL object is gone.
    void Stop();

    CWindow& GetWindow()
    {
        return m_window;
    }
    const CWindow& GetWindow() const
    {
        return m_window;
    }

    // Closed if sound was not asked for or no output could be opened. Its
    // sounds and sources must be gone before Stop.
    CAudioDevice& GetAudio()
    {
        return m_audio;
    }
    const CAudioDevice& GetAudio() const
    {
        return m_audio;
    }

    // Whether sound was asked for and could start.
    bool HasAudio() const
    {
        return m_bAudio;
    }

private:
    CWindow m_window;
    CAudioDevice m_audio;
    bool m_bStarted = false;
    bool m_bAudio = false;
};

} // namespace amber
