/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    platform.hpp
 * Purpose: Starts SDL with the subsystems a program needs and opens its
 *          window; stops both again in the right order.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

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

    // Whether sound was asked for and could start.
    bool HasAudio() const
    {
        return m_bAudio;
    }

private:
    CWindow m_window;
    bool m_bStarted = false;
    bool m_bAudio = false;
};

} // namespace amber
