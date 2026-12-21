/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    imgui_layer.hpp
 * Purpose: Dear ImGui on the window of the explorer or the engine: context,
 *          SDL3 backend, theme and interface font. The drawing side is in
 *          render/imgui_renderer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <SDL3/SDL.h>

namespace amber
{

class CWindow;

namespace ui
{

class CImGuiLayer
{
public:
    CImGuiLayer() = default;
    // Calls Stop.
    ~CImGuiLayer();

    CImGuiLayer(const CImGuiLayer&) = delete;
    CImGuiLayer& operator=(const CImGuiLayer&) = delete;

    // Creates the context on the window, with the theme and the interface
    // font. szIniFile keeps the window layout; nullptr keeps none. It must
    // stay valid until Stop. Returns false and logs the reason.
    bool Start(const CWindow& window, const char* szIniFile, bool bDocking);

    // Safe to call repeatedly and after a failed Start. Must happen before
    // the window goes away.
    void Stop();

    bool IsStarted() const
    {
        return m_bStarted;
    }

    // Feed every SDL event.
    void ProcessEvent(const SDL_Event& event) const;

    // Call before frames are built again after a pause in which events were not
    // fed: what was held then may have been released since.
    void ForgetInput() const;

    // Between the two the frame of Dear ImGui is built; EndFrame draws it
    // over what the window holds.
    void BeginFrame() const;
    void EndFrame() const;

private:
    bool m_bStarted = false;
};

} // namespace ui

} // namespace amber
