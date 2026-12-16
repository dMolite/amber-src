/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    window.cpp
 * Purpose: The application window on top of SDL.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/window.hpp"

#include "core/config.hpp"
#include "core/log.hpp"

namespace amber
{

CWindow::~CWindow()
{
    Destroy();
}

bool CWindow::Create(const CConfig& config, const std::string& strTitle, SDL_WindowFlags uRendererFlags)
{
    SDL_WindowFlags uFlags = uRendererFlags | SDL_WINDOW_RESIZABLE;
    if (config.IsFullscreen())
    {
        uFlags |= SDL_WINDOW_FULLSCREEN;
    }

    m_pWindow = SDL_CreateWindow(strTitle.c_str(), config.GetWindowWidth(), config.GetWindowHeight(), uFlags);
    if (m_pWindow == nullptr)
    {
        LogError("SDL_CreateWindow failed: {}", SDL_GetError());
        return false;
    }

    return true;
}

void CWindow::Destroy()
{
    if (m_pWindow != nullptr)
    {
        SDL_DestroyWindow(m_pWindow);
        m_pWindow = nullptr;
    }
}

void CWindow::GetPixelSize(int& iWidth, int& iHeight) const
{
    iWidth = 0;
    iHeight = 0;
    SDL_GetWindowSizeInPixels(m_pWindow, &iWidth, &iHeight);
}

void CWindow::SetTitle(const std::string& strTitle)
{
    SDL_SetWindowTitle(m_pWindow, strTitle.c_str());
}

void CWindow::SetMouseCaptured(bool bCaptured)
{
    if (!SDL_SetWindowRelativeMouseMode(m_pWindow, bCaptured))
    {
        LogWarning("Cannot change mouse capture: {}", SDL_GetError());
    }
}

bool CWindow::IsMouseCaptured() const
{
    return SDL_GetWindowRelativeMouseMode(m_pWindow);
}

bool CWindow::IsMinimized() const
{
    return (SDL_GetWindowFlags(m_pWindow) & SDL_WINDOW_MINIMIZED) != 0;
}

} // namespace amber
