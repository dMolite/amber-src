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
#include "toolkit/files.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace amber
{

// Messages the developer console keeps; the log file holds all.
static constexpr std::size_t LOG_HISTORY_SIZE = 2000;

// A file or folder that does not exist as given is looked up in the game data
// folder.
static std::string FindGameFile(const std::string& strPath, const std::string& strGameDataPath)
{
    if (!SDL_GetPathInfo(strPath.c_str(), nullptr) && !strGameDataPath.empty())
    {
        return strGameDataPath + "/" + strPath;
    }
    return strPath;
}

// The level files to measure: each argument is a level file or a folder, whose
// .grf files all count; without arguments the game data folder.
static std::vector<std::string> FindMeasureLevels(int iArgumentCount, char** pArguments,
                                                  const std::string& strGameDataPath)
{
    std::vector<std::string> vecNames(pArguments + 2, pArguments + iArgumentCount);
    if (vecNames.empty() && !strGameDataPath.empty())
    {
        vecNames.push_back(strGameDataPath);
    }
    std::vector<std::string> vecLevels;
    for (const std::string& strName : vecNames)
    {
        const std::string strPath = FindGameFile(strName, strGameDataPath);
        SDL_PathInfo info{};
        if (SDL_GetPathInfo(strPath.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY)
        {
            for (const std::filesystem::path& level :
                 toolkit::FindFilesWithExtension(toolkit::PathFromUtf8(strPath), ".grf"))
            {
                vecLevels.push_back(toolkit::PathToUtf8(level));
            }
        }
        else
        {
            vecLevels.push_back(strPath);
        }
    }
    return vecLevels;
}

// "--view <level.grf> [object]" starts the model viewer and "--world" with the
// same arguments the world viewer. "--measure [level.grf|folder ...]" measures
// the frame times of the levels, see FindMeasureLevels.
static SViewOptions ParseViewOptions(int iArgumentCount, char** pArguments, const std::string& strGameDataPath)
{
    SViewOptions options;
    if (iArgumentCount < 2)
    {
        return options;
    }
    const std::string_view strMode = pArguments[1];
    if (strMode == "--measure")
    {
        options.bMeasure = true;
        options.vecMeasureLevels = FindMeasureLevels(iArgumentCount, pArguments, strGameDataPath);
        return options;
    }
    if ((strMode != "--view" && strMode != "--world") || iArgumentCount < 3 || iArgumentCount > 4)
    {
        LogWarning("Usage: amber_render [--view|--world <level.grf> [object]] [--measure [level.grf|folder ...]]");
        return options;
    }

    options.bWorld = strMode == "--world";
    options.strFile = FindGameFile(pArguments[2], strGameDataPath);
    if (iArgumentCount == 4)
    {
        options.strObject = pArguments[3];
    }
    return options;
}

static int RunApplication(int iArgumentCount, char** pArguments)
{
    CApplication application({"Amber Render", GetVersionText(), "amber.log", LOG_HISTORY_SIZE});
    const CConfig& config = application.GetConfig();

    // The engine must be gone before the application stops logging.
    int iResult = 0;
    {
        CEngine engine(config, *application.GetLogHistory(), GetVersionText(),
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
