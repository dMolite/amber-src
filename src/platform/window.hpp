/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    window.hpp
 * Purpose: The application window. The renderer adds its context to it
 *          (render_context.hpp). Releases the window automatically.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace amber
{

class CConfig;

class CWindow
{
public:
    CWindow() = default;
    ~CWindow();

    CWindow(const CWindow&) = delete;
    CWindow& operator=(const CWindow&) = delete;

    // Opens the window with the flags the renderer asks for
    // (CRenderContext::PrepareWindow). SDL video must be initialized
    // (platform.hpp). Returns false and logs the reason.
    bool Create(const CConfig& config, const std::string& strTitle, SDL_WindowFlags uRendererFlags);

    // Safe to call repeatedly. Must happen after the render context is
    // destroyed and before SDL_Quit.
    void Destroy();

    // Size of the drawable area in pixels.
    void GetPixelSize(int& iWidth, int& iHeight) const;
    void SetTitle(const std::string& strTitle);

    // A captured mouse is hidden and reports relative movement only.
    void SetMouseCaptured(bool bCaptured);
    bool IsMouseCaptured() const;
    bool IsMinimized() const;

    // For code that works on SDL directly, such as the render context and the
    // backend of Dear ImGui. Null before Create.
    SDL_Window* GetSdlWindow() const
    {
        return m_pWindow;
    }

private:
    SDL_Window* m_pWindow = nullptr;
};

} // namespace amber
