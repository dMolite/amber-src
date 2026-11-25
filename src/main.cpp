/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    main.cpp
 * Purpose: Program entry point. Opens a window with an OpenGL 4.6 core
 *          context and clears it every frame. Placeholder until the real
 *          engine loop exists.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_opengl.h>

namespace amber
{

constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 720;

// Requests the OpenGL version the project targets (see plan/03-entscheidungen).
static void RequestGlContext()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
}

static int Run()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    RequestGlContext();

    SDL_Window* pWindow = SDL_CreateWindow("Amber Render", WINDOW_WIDTH, WINDOW_HEIGHT,
                                           SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (pWindow == nullptr)
    {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext pGlContext = SDL_GL_CreateContext(pWindow);
    if (pGlContext == nullptr)
    {
        SDL_Log("OpenGL 4.6 context creation failed: %s", SDL_GetError());
        SDL_DestroyWindow(pWindow);
        SDL_Quit();
        return 1;
    }

    SDL_GL_SetSwapInterval(1);
    SDL_Log("OpenGL: %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    bool bRunning = true;
    while (bRunning)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
            {
                bRunning = false;
            }
        }

        glClearColor(0.95F, 0.62F, 0.15F, 1.0F); // amber
        glClear(GL_COLOR_BUFFER_BIT);
        SDL_GL_SwapWindow(pWindow);
    }

    SDL_GL_DestroyContext(pGlContext);
    SDL_DestroyWindow(pWindow);
    SDL_Quit();
    return 0;
}

} // namespace amber

int main(int, char**)
{
    return amber::Run();
}
