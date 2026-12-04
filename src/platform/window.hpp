/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    window.hpp
 * Purpose: The application window together with its OpenGL context. Releases
 *          both automatically.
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

    // Opens the window, creates the OpenGL context and loads the GL functions.
    // SDL video must be initialised. Returns false and logs the reason.
    bool Create(const CConfig& config);

    // Safe to call repeatedly. Must happen before SDL_Quit.
    void Destroy();

    void SwapBuffers();

    // Size of the drawable area in pixels.
    void GetPixelSize(int& iWidth, int& iHeight) const;
    void SetTitle(const std::string& strTitle);

    // A captured mouse is hidden and reports relative movement only.
    void SetMouseCaptured(bool bCaptured);
    bool IsMouseCaptured() const;
    bool IsMinimized() const;

    // For libraries that work on SDL and OpenGL directly, such as the backends
    // of Dear ImGui in the explorer. Null before Create.
    SDL_Window* GetSdlWindow() const
    {
        return m_pWindow;
    }

    SDL_GLContext GetGlContext() const
    {
        return m_pGlContext;
    }

private:
    SDL_Window* m_pWindow = nullptr;
    SDL_GLContext m_pGlContext = nullptr;
};

} // namespace amber
