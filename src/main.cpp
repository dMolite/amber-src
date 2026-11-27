/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    main.cpp
 * Purpose: Program entry point. Sets up logging and configuration and runs the
 *          engine.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/config.hpp"
#include "core/engine.hpp"
#include "core/log.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <string>
#include <string_view>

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

// "--view <level.grf> [object]" starts the model viewer and "--world" with the
// same arguments the world viewer. A file that does not exist as given is looked
// up in the game data folder.
static SViewOptions ParseViewOptions(int iArgumentCount, char** pArguments, const std::string& strGameDataPath)
{
    SViewOptions options;
    if (iArgumentCount < 2)
    {
        return options;
    }
    const std::string_view strMode = pArguments[1];
    if ((strMode != "--view" && strMode != "--world") || iArgumentCount < 3 || iArgumentCount > 4)
    {
        LogWarning("Usage: amber_render [--view|--world <level.grf> [object]]");
        return options;
    }

    options.bWorld = strMode == "--world";
    options.strFile = pArguments[2];
    if (!SDL_GetPathInfo(options.strFile.c_str(), nullptr) && !strGameDataPath.empty())
    {
        options.strFile = strGameDataPath + "/" + options.strFile;
    }
    if (iArgumentCount == 4)
    {
        options.strObject = pArguments[3];
    }
    return options;
}

static int RunApplication(int iArgumentCount, char** pArguments)
{
    const std::string strBaseDirectory = GetBaseDirectory();
    InitLogging(strBaseDirectory + "amber.log");
    LogInfo("Amber Render starting");

    CConfig config;
    if (!config.Load(strBaseDirectory + "amber.toml"))
    {
        LogWarning("Continuing with default settings");
    }
    CheckGameDataPath(config.GetGameDataPath());

    // The engine must be gone before logging shuts down.
    int iResult = 0;
    {
        CEngine engine(config, ParseViewOptions(iArgumentCount, pArguments, config.GetGameDataPath()));
        iResult = engine.Run();
    }

    LogInfo("Amber Render exiting with code {}", iResult);
    ShutdownLogging();
    return iResult;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    return amber::RunApplication(iArgumentCount, pArguments);
}
