/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    render_context.hpp
 * Purpose: The OpenGL context on the window: creates it, loads the functions,
 *          switches debug output and V-Sync and shows the finished picture.
 *          Releases the context automatically.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <SDL3/SDL_video.h>

namespace amber
{

class CRenderContext
{
public:
    CRenderContext() = default;
    // Calls Destroy.
    ~CRenderContext();

    CRenderContext(const CRenderContext&) = delete;
    CRenderContext& operator=(const CRenderContext&) = delete;
    CRenderContext(CRenderContext&&) = delete;
    CRenderContext& operator=(CRenderContext&&) = delete;

    // Asks SDL for the context the renderer needs and returns the flags the
    // window must be created with. Call it before the window is created.
    static SDL_WindowFlags PrepareWindow();

    // Creates the context on pWindow, which must outlive it. Returns false and
    // logs the reason.
    bool Create(SDL_Window* pWindow, bool bVSync);

    // Safe to call repeatedly. Everything that holds OpenGL objects must be
    // released before.
    void Destroy();

    // Shows the finished picture in the window.
    void Present();

private:
    SDL_Window* m_pWindow = nullptr;
    SDL_GLContext m_pContext = nullptr;
};

} // namespace amber
