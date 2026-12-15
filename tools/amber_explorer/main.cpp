/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    main.cpp
 * Purpose: Entry point of the Amber Explorer, the graphical tool to look into
 *          the files of the game. Sets up logging and configuration and runs
 *          the explorer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/config.hpp"
#include "core/log.hpp"
#include "core/log_history.hpp"
#include "explorer.hpp"
#include "platform/paths.hpp"
#include "version.hpp"

#include <SDL3/SDL_main.h>
#include <SDL3/SDL_messagebox.h>

#include <cstddef>
#include <cstdio>
#include <exception>
#include <string>

namespace amber::explorer
{

// Messages the Log panel keeps; the log file holds all.
constexpr std::size_t LOG_HISTORY_SIZE = 5000;

// strStartFile: a file to open at once, empty for none.
static int RunApplication(const std::string& strStartFile)
{
    // The Log panel also shows the messages from before the window opens.
    CLogHistory logHistory(LOG_HISTORY_SIZE);
    const std::string strBaseDirectory = GetBaseDirectory();
    InitLogging(strBaseDirectory + "amber_explorer.log");
    SetLogHistory(&logHistory);
    LogInfo("Amber Explorer {} starting", GetVersionText());

    // The same settings as the game: window size, V-Sync, game data folder.
    CConfig config;
    if (!config.Load(strBaseDirectory + "amber.toml"))
    {
        LogWarning("Continuing with default settings");
    }

    int iResult = 0;
    {
        CExplorer explorer(config, strBaseDirectory, logHistory);
        iResult = explorer.Run(strStartFile);
    }
    LogInfo("Amber Explorer exiting with code {}", iResult);
    ShutdownLogging();
    return iResult;
}

} // namespace amber::explorer

// amber_explorer [file.grf|file.scn]
// SDL hands the arguments over as UTF-8 on every system.
int main(int iArgumentCount, char** pArguments)
{
    try
    {
        return amber::explorer::RunApplication(iArgumentCount > 1 ? pArguments[1] : "");
    }
    catch (const std::exception& error)
    {
        // Release builds have no console, so the message is also shown.
        std::fprintf(stderr, "Amber Explorer: %s\n", error.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Amber Explorer", error.what(), nullptr);
        return 1;
    }
}
