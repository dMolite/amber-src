/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    engine.cpp
 * Purpose: Main loop: events, fixed simulation steps, drawing the viewers
 *          and the debug overlay.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/engine.hpp"

#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"
#include "ui/theme.hpp"
#include "viewer/model_viewer.hpp"
#include "viewer/world_viewer.hpp"

#include <imgui.h>

#include <SDL3/SDL.h>

#include <utility>

namespace amber
{

namespace
{

constexpr double STATISTICS_INTERVAL_SECONDS = 1.0;
// Pause per frame while minimized, because V-Sync may not block then.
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
    // Without Dear ImGui the engine runs on, only without the overlay.
    if (!m_imgui.Start(m_window, nullptr, false))
    {
        m_imgui.Stop();
        LogWarning("The debug overlay is not available");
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
    m_imgui.Stop();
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
        // Only while it is drawn: Dear ImGui keeps the events until its next
        // frame.
        if (m_bOverlay)
        {
            m_imgui.ProcessEvent(event);
        }
        if (IsForGame(event))
        {
            m_input.HandleEvent(event);
        }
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

    if (m_input.WasPressed(EAction::TOGGLE_OVERLAY) && m_imgui.IsStarted())
    {
        SetOverlay(!m_bOverlay);
    }
    // The first press of Menu closes the overlay or frees the mouse, the next
    // one quits.
    if (m_input.WasPressed(EAction::MENU))
    {
        if (m_bOverlay)
        {
            SetOverlay(false);
        }
        else if (m_window.IsMouseCaptured())
        {
            m_window.SetMouseCaptured(false);
        }
        else
        {
            m_bRunning = false;
        }
    }
    else if (m_input.WasPressed(EAction::PRIMARY) && !m_window.IsMouseCaptured() && !m_bOverlay)
    {
        m_window.SetMouseCaptured(true);
    }

    // With the overlay open the mouse stays free and turns the camera while a
    // button is held that was pressed in the scene.
    if (m_bOverlay)
    {
        m_bDragging = (m_bDragging || m_input.WasPressed(EAction::PRIMARY)) && m_input.IsDown(EAction::PRIMARY);
    }
    const bool bLook = m_window.IsMouseCaptured() || m_bDragging;

    // Always consumed, so that movement cannot pile up.
    float flMouseX = 0.0F;
    float flMouseY = 0.0F;
    m_input.ConsumeMouseDelta(flMouseX, flMouseY);

    if (m_upViewer && m_upViewer->Update(m_input, bLook, flMouseX, flMouseY))
    {
        m_window.SetTitle(m_upViewer->GetTitle());
    }
    if (m_upWorld && m_upWorld->Update(m_input, bLook, flMouseX, flMouseY))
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
    }
    else
    {
        RenderViewers(iWidth, iHeight, dAlpha);
    }
    if (m_bOverlay)
    {
        m_imgui.BeginFrame();
        DrawOverlay();
        m_imgui.EndFrame();
    }
}

void CEngine::RenderViewers(int iWidth, int iHeight, double dAlpha)
{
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

bool CEngine::IsForGame(const SDL_Event& event) const
{
    if (!m_bOverlay)
    {
        return true;
    }
    const ImGuiIO& io = ImGui::GetIO();
    switch (event.type)
    {
        // Releases always pass, so that nothing stays held.
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            return !io.WantCaptureMouse;
        case SDL_EVENT_KEY_DOWN:
            return !io.WantCaptureKeyboard;
        default:
            return true;
    }
}

void CEngine::SetOverlay(bool bOpen)
{
    m_bOverlay = bOpen;
    m_bDragging = false;
    if (bOpen)
    {
        m_window.SetMouseCaptured(false);
    }
    LogInfo("Debug overlay {}", bOpen ? "open" : "closed");
}

void CEngine::DrawOverlay() const
{
    const ImGuiIO& io = ImGui::GetIO();
    const float flMargin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(flMargin, flMargin), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Amber Render", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextColored(ui::palette::AMBER, "%.0f frames/s", io.Framerate);
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_MUTED, "(%.1f ms)", io.Framerate > 0.0F ? 1000.0F / io.Framerate : 0.0F);
        if (m_upWorld)
        {
            ImGui::TextUnformatted(m_upWorld->GetTitle().c_str());
        }
        else if (m_upViewer)
        {
            ImGui::TextUnformatted(m_upViewer->GetTitle().c_str());
        }
        ImGui::Separator();
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "F1 or Escape closes the overlay");
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Drag in the scene to turn, W A S D to move");
    }
    ImGui::End();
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
