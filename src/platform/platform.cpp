/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    platform.cpp
 * Purpose: SDL start, window and sound output, see platform.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/platform.hpp"

#include "core/log.hpp"

namespace amber
{

CPlatform::~CPlatform()
{
    Stop();
}

bool CPlatform::Start(const CConfig& config, const SPlatformSettings& settings, SDL_WindowFlags uRendererFlags)
{
    SDL_InitFlags uFlags = SDL_INIT_VIDEO;
    if (settings.bGamepads)
    {
        uFlags |= SDL_INIT_GAMEPAD;
    }
    if (!SDL_Init(uFlags))
    {
        LogError("SDL_Init failed: {}", SDL_GetError());
        return false;
    }
    m_bStarted = true;

    if (settings.bAudio)
    {
        m_bAudio = SDL_InitSubSystem(SDL_INIT_AUDIO);
        if (!m_bAudio)
        {
            LogWarning("No sound: {}", SDL_GetError());
        }
        // Logs the reason itself; the program runs on without it.
        m_audio.Open();
    }
    return m_window.Create(config, settings.strTitle, uRendererFlags);
}

void CPlatform::Stop()
{
    m_audio.Close();
    m_window.Destroy();
    if (m_bStarted)
    {
        SDL_Quit();
        m_bStarted = false;
        m_bAudio = false;
    }
}

} // namespace amber
