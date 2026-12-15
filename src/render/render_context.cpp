/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    render_context.cpp
 * Purpose: The OpenGL context on the window, see render_context.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/render_context.hpp"

#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"

namespace amber
{

CRenderContext::~CRenderContext()
{
    Destroy();
}

SDL_WindowFlags CRenderContext::PrepareWindow()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, gl::REQUIRED_MAJOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, gl::REQUIRED_MINOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
#ifndef NDEBUG
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
    return SDL_WINDOW_OPENGL;
}

bool CRenderContext::Create(SDL_Window* pWindow, bool bVSync)
{
    m_pContext = SDL_GL_CreateContext(pWindow);
    if (m_pContext == nullptr)
    {
        LogError("OpenGL {}.{} context creation failed: {}", gl::REQUIRED_MAJOR_VERSION, gl::REQUIRED_MINOR_VERSION,
                 SDL_GetError());
        return false;
    }
    m_pWindow = pWindow;

    if (!gl::Load())
    {
        Destroy();
        return false;
    }
#ifndef NDEBUG
    gl::EnableDebugOutput();
#endif

    if (!SDL_GL_SetSwapInterval(bVSync ? 1 : 0))
    {
        LogWarning("Cannot set V-Sync: {}", SDL_GetError());
    }
    LogInfo("OpenGL: {}", reinterpret_cast<const char*>(gl::GetString(GL_VERSION)));
    return true;
}

void CRenderContext::Destroy()
{
    if (m_pContext != nullptr)
    {
        SDL_GL_DestroyContext(m_pContext);
        m_pContext = nullptr;
    }
    m_pWindow = nullptr;
}

void CRenderContext::Present()
{
    SDL_GL_SwapWindow(m_pWindow);
}

} // namespace amber
