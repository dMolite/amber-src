/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    window.cpp
 * Purpose: Window and OpenGL context creation on top of SDL.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/window.hpp"

#include "core/config.hpp"
#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"

namespace amber
{

namespace
{

// Requests the OpenGL version the project targets.
void RequestGlContext()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, gl::REQUIRED_MAJOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, gl::REQUIRED_MINOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
#ifndef NDEBUG
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
}

} // namespace

CWindow::~CWindow()
{
    Destroy();
}

bool CWindow::Create(const CConfig& config)
{
    RequestGlContext();

    SDL_WindowFlags uFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
    if (config.IsFullscreen())
    {
        uFlags |= SDL_WINDOW_FULLSCREEN;
    }

    m_pWindow = SDL_CreateWindow("Amber Render", config.GetWindowWidth(), config.GetWindowHeight(), uFlags);
    if (m_pWindow == nullptr)
    {
        LogError("SDL_CreateWindow failed: {}", SDL_GetError());
        return false;
    }

    m_pGlContext = SDL_GL_CreateContext(m_pWindow);
    if (m_pGlContext == nullptr)
    {
        LogError("OpenGL {}.{} context creation failed: {}", gl::REQUIRED_MAJOR_VERSION, gl::REQUIRED_MINOR_VERSION,
                 SDL_GetError());
        Destroy();
        return false;
    }

    if (!gl::Load())
    {
        Destroy();
        return false;
    }
#ifndef NDEBUG
    gl::EnableDebugOutput();
#endif

    if (!SDL_GL_SetSwapInterval(config.IsVSyncEnabled() ? 1 : 0))
    {
        LogWarning("Cannot set V-Sync: {}", SDL_GetError());
    }
    LogInfo("OpenGL: {}", reinterpret_cast<const char*>(gl::GetString(GL_VERSION)));
    return true;
}

void CWindow::Destroy()
{
    if (m_pGlContext != nullptr)
    {
        SDL_GL_DestroyContext(m_pGlContext);
        m_pGlContext = nullptr;
    }
    if (m_pWindow != nullptr)
    {
        SDL_DestroyWindow(m_pWindow);
        m_pWindow = nullptr;
    }
}

void CWindow::SwapBuffers()
{
    SDL_GL_SwapWindow(m_pWindow);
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
