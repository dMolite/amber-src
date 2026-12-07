/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    engine.cpp
 * Purpose: Main loop. Update and Render are placeholders until there is a
 *          world to simulate and draw.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/engine.hpp"

#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"
#include "viewer/model_viewer.hpp"
#include "viewer/world_viewer.hpp"

#include <SDL3/SDL.h>

#include <utility>

namespace amber
{

namespace
{

constexpr double STATISTICS_INTERVAL_SECONDS = 1.0;
// Pause per frame while minimised, because V-Sync may not block then.
constexpr Uint32 MINIMIZED_DELAY_MS = 10;

} // namespace

CEngine::CEngine(const CConfig& config, SViewOptions viewOptions)
    : m_config(config), m_viewOptions(std::move(viewOptions))
{
}

CEngine::~CEngine()
{
    Shutdown();
}

int CEngine::Run()
{
    if (!Initialize())
    {
        return 1;
    }

    m_bRunning = true;
    Uint64 uLastTime = SDL_GetTicksNS();
    while (m_bRunning)
    {
        const Uint64 uNow = SDL_GetTicksNS();
        const double dFrameSeconds = static_cast<double>(uNow - uLastTime) / static_cast<double>(SDL_NS_PER_SECOND);
        uLastTime = uNow;
        m_frameTimer.AddFrameTime(dFrameSeconds);

        ProcessEvents();

        while (m_bRunning && m_frameTimer.ConsumeTick())
        {
            Update();
            m_input.ConsumePresses();
        }

        if (m_window.IsMinimized())
        {
            SDL_Delay(MINIMIZED_DELAY_MS);
        }
        else
        {
            Render(m_frameTimer.GetAlpha());
            m_window.SwapBuffers();
            ++m_iFrameCount;
        }

        LogStatistics(dFrameSeconds);
    }

    return 0;
}

bool CEngine::Initialize()
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    {
        LogError("SDL_Init failed: {}", SDL_GetError());
        return false;
    }

    if (!m_window.Create(m_config))
    {
        return false;
    }

    if (!m_viewOptions.strFile.empty() && m_viewOptions.bWorld)
    {
        m_upWorld = std::make_unique<CWorldViewer>();
        if (!m_upWorld->Load(m_viewOptions.strFile, m_viewOptions.strObject))
        {
            return false;
        }
        m_window.SetTitle(m_upWorld->GetTitle());
    }
    else if (!m_viewOptions.strFile.empty())
    {
        m_upViewer = std::make_unique<CModelViewer>();
        if (!m_upViewer->Load(m_viewOptions.strFile, m_viewOptions.strObject))
        {
            return false;
        }
        m_window.SetTitle(m_upViewer->GetTitle());
    }
    return true;
}

void CEngine::Shutdown()
{
    // SDL objects have to go before SDL itself.
    m_input.Shutdown();
    // The viewers release OpenGL objects, so they go before the window.
    m_upViewer.reset();
    m_upWorld.reset();
    m_framebuffer.Reset();
    m_window.Destroy();
    SDL_Quit();
}

void CEngine::ProcessEvents()
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
            m_bRunning = false;
        }
        m_input.HandleEvent(event);
    }
}

void CEngine::Update()
{
    ++m_iTickCount;

    for (int i = 0; i < static_cast<int>(EAction::COUNT); ++i)
    {
        const EAction eAction = static_cast<EAction>(i);
        if (m_input.WasPressed(eAction))
        {
            LogDebug("Input: {} pressed", GetActionName(eAction));
        }
    }

    // The first press of Menu frees the mouse, the next one quits.
    if (m_input.WasPressed(EAction::MENU))
    {
        if (m_window.IsMouseCaptured())
        {
            m_window.SetMouseCaptured(false);
        }
        else
        {
            m_bRunning = false;
        }
    }
    else if (m_input.WasPressed(EAction::PRIMARY) && !m_window.IsMouseCaptured())
    {
        m_window.SetMouseCaptured(true);
    }

    // Always consumed, so that movement cannot pile up.
    float flMouseX = 0.0F;
    float flMouseY = 0.0F;
    m_input.ConsumeMouseDelta(flMouseX, flMouseY);

    if (m_upViewer && m_upViewer->Update(m_input, m_window.IsMouseCaptured(), flMouseX, flMouseY))
    {
        m_window.SetTitle(m_upViewer->GetTitle());
    }
    if (m_upWorld && m_upWorld->Update(m_input, m_window.IsMouseCaptured(), flMouseX, flMouseY))
    {
        m_window.SetTitle(m_upWorld->GetTitle());
    }
}

void CEngine::Render(double dAlpha)
{
    int iWidth = 0;
    int iHeight = 0;
    m_window.GetPixelSize(iWidth, iHeight);
    if (!m_upViewer && !m_upWorld)
    {
        gl::ClearColor(0.95F, 0.62F, 0.15F, 1.0F); // amber
        gl::Clear(GL_COLOR_BUFFER_BIT);
        return;
    }

    // Without a picture, for example at the size 0, the viewers draw straight
    // into the window.
    const bool bOffscreen = m_framebuffer.Resize(iWidth, iHeight);
    if (bOffscreen)
    {
        m_framebuffer.Bind();
    }
    if (m_upViewer)
    {
        m_upViewer->Render(iWidth, iHeight, dAlpha);
    }
    else
    {
        m_upWorld->Render(iWidth, iHeight, dAlpha);
    }
    if (bOffscreen)
    {
        m_framebuffer.CopyToWindow(iWidth, iHeight);
    }
}

void CEngine::LogStatistics(double dFrameSeconds)
{
    m_dStatisticsSeconds += dFrameSeconds;
    if (m_dStatisticsSeconds < STATISTICS_INTERVAL_SECONDS)
    {
        return;
    }

    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    m_input.GetMoveAxis(flMoveX, flMoveY);
    LogDebug("{:.0f} frames/s, {:.0f} ticks/s, move {:.2f} {:.2f}", m_iFrameCount / m_dStatisticsSeconds,
             m_iTickCount / m_dStatisticsSeconds, flMoveX, flMoveY);

    m_dStatisticsSeconds = 0.0;
    m_iFrameCount = 0;
    m_iTickCount = 0;
}

} // namespace amber
