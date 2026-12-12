/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    engine.hpp
 * Purpose: Owns the engine subsystems and runs the main loop with a fixed
 *          simulation step and free rendering.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/frame_timer.hpp"
#include "input/input.hpp"
#include "platform/window.hpp"
#include "render/framebuffer.hpp"
#include "ui/details_view.hpp"
#include "ui/imgui_layer.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

namespace amber
{

class CConfig;
class CModelViewer;
class CWorldViewer;

// What a viewer should show. Without a file the viewers stay off.
struct SViewOptions
{
    std::string strFile;
    std::string strObject;
    // The whole level instead of single models.
    bool bWorld = false;
};

class CEngine
{
public:
    // config must outlive the engine.
    explicit CEngine(const CConfig& config, SViewOptions viewOptions = {});
    ~CEngine();

    CEngine(const CEngine&) = delete;
    CEngine& operator=(const CEngine&) = delete;

    // Initializes everything and runs until the user quits. Returns the exit
    // code of the program.
    int Run();

private:
    bool Initialize();
    void Shutdown();
    void ProcessEvents();
    void Update();
    void Render(double dAlpha);
    // Draws the model or level viewer into the window.
    void RenderViewers(int iWidth, int iHeight, double dAlpha);
    void LogStatistics(double dFrameSeconds);
    // False for an event the open overlay takes for itself, so that typing or
    // clicking in its windows does not move the camera.
    bool IsForGame(const SDL_Event& event) const;
    // Opens or closes the debug overlay; while it is open the mouse is free.
    void SetOverlay(bool bOpen);
    void DrawOverlay();
    // The window with the placement selected in the level.
    void DrawSelection();
    // Selects what lies under the mouse in the level.
    void SelectAtMouse() const;

    const CConfig& m_config;
    CWindow m_window;
    CInput m_input;
    CFrameTimer m_frameTimer;
    SViewOptions m_viewOptions;
    // At most one of the two exists.
    std::unique_ptr<CModelViewer> m_upViewer;
    std::unique_ptr<CWorldViewer> m_upWorld;
    // The viewers draw into this picture, which is then copied into the window.
    CFramebuffer m_framebuffer;
    bool m_bRunning = false;
    // The debug overlay of Dear ImGui, switched with F1.
    ui::CImGuiLayer m_imgui;
    bool m_bOverlay = false;
    // While the overlay is open, dragging in the scene turns the camera; a
    // press that hardly moves selects instead.
    bool m_bDragging = false;
    float m_flDragDistance = 0.0F;
    ui::CDetailsView m_detailsView;
    std::optional<std::size_t> m_shownSelection;

    double m_dStatisticsSeconds = 0.0;
    int m_iFrameCount = 0;
    int m_iTickCount = 0;
};

} // namespace amber
