/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    main.cpp
 * Purpose: Program entry point. Starts the application (logging, config) and
 *          runs the engine.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/log.hpp"
#include "core/version.hpp"
#include "engine/engine.hpp"
#include "platform/application.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <string>
#include <string_view>

namespace amber
{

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
    CApplication application({"Amber Render", GetVersionText(), "amber.log", 0});
    const CConfig& config = application.GetConfig();

    // The engine must be gone before the application stops logging.
    int iResult = 0;
    {
        CEngine engine(config, GetVersionText(),
                       ParseViewOptions(iArgumentCount, pArguments, config.GetGameDataPath()));
        iResult = engine.Run();
    }
    return application.Finish(iResult);
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    return amber::RunApplication(iArgumentCount, pArguments);
}
