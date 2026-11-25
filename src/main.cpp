/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    main.cpp
 * Purpose: Program entry point. Sets up logging and configuration, opens a
 *          window with an OpenGL 4.6 core context and clears it every frame.
 *          The loop is a placeholder until the real engine loop exists.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/config.hpp"
#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <string>

namespace amber
{

// Folder of the executable, with trailing separator. Config and log live there,
// so it has to be writable. Falls back to the working directory if the platform
// cannot report it.
static std::string GetBaseDirectory()
{
    // The string is owned by SDL and must not be freed.
    const char* szPath = SDL_GetBasePath();
    return szPath != nullptr ? std::string(szPath) : std::string();
}

static void CheckGameDataPath(const std::string& strPath)
{
    if (strPath.empty())
    {
        LogWarning("No game data path set (game.data_path in the config)");
        return;
    }

    SDL_PathInfo info;
    if (!SDL_GetPathInfo(strPath.c_str(), &info) || info.type != SDL_PATHTYPE_DIRECTORY)
    {
        LogWarning("Game data path '{}' is not a folder", strPath);
        return;
    }

    LogInfo("Game data path: '{}'", strPath);
}

// Requests the OpenGL version the project targets.
static void RequestGlContext()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, gl::REQUIRED_MAJOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, gl::REQUIRED_MINOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
#ifndef NDEBUG
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
}

static int Run(const CConfig& config)
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        LogError("SDL_Init failed: {}", SDL_GetError());
        return 1;
    }

    RequestGlContext();

    SDL_WindowFlags uFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE;
    if (config.IsFullscreen())
    {
        uFlags |= SDL_WINDOW_FULLSCREEN;
    }

    SDL_Window* pWindow =
        SDL_CreateWindow("Amber Render", config.GetWindowWidth(), config.GetWindowHeight(), uFlags);
    if (pWindow == nullptr)
    {
        LogError("SDL_CreateWindow failed: {}", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext pGlContext = SDL_GL_CreateContext(pWindow);
    if (pGlContext == nullptr)
    {
        LogError("OpenGL 4.6 context creation failed: {}", SDL_GetError());
        SDL_DestroyWindow(pWindow);
        SDL_Quit();
        return 1;
    }

    if (!gl::Load())
    {
        SDL_GL_DestroyContext(pGlContext);
        SDL_DestroyWindow(pWindow);
        SDL_Quit();
        return 1;
    }
#ifndef NDEBUG
    gl::EnableDebugOutput();
#endif

    if (!SDL_GL_SetSwapInterval(config.IsVSyncEnabled() ? 1 : 0))
    {
        LogWarning("Cannot set V-Sync: {}", SDL_GetError());
    }
    LogInfo("OpenGL: {}", reinterpret_cast<const char*>(gl::GetString(GL_VERSION)));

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

        gl::ClearColor(0.95F, 0.62F, 0.15F, 1.0F); // amber
        gl::Clear(GL_COLOR_BUFFER_BIT);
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
    const std::string strBaseDirectory = amber::GetBaseDirectory();
    amber::InitLogging(strBaseDirectory + "amber.log");
    amber::LogInfo("Amber Render starting");

    amber::CConfig config;
    if (!config.Load(strBaseDirectory + "amber.toml"))
    {
        amber::LogWarning("Continuing with default settings");
    }
    amber::CheckGameDataPath(config.GetGameDataPath());

    const int iResult = amber::Run(config);

    amber::LogInfo("Amber Render exiting with code {}", iResult);
    amber::ShutdownLogging();
    return iResult;
}
