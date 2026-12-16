/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    application.cpp
 * Purpose: Base folder, logging and config, see application.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/application.hpp"

#include "core/log.hpp"
#include "platform/paths.hpp"

#include <SDL3/SDL_filesystem.h>

#include <utility>

namespace amber
{

namespace
{

void CheckGameDataPath(const std::string& strPath)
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

} // namespace

CApplication::CApplication(SApplicationSettings settings)
    : m_settings(std::move(settings)), m_strBaseDirectory(amber::GetBaseDirectory())
{
    if (m_settings.uLogHistorySize > 0)
    {
        m_upLogHistory = std::make_unique<CLogHistory>(m_settings.uLogHistorySize);
    }
    // Without the file the messages still go to the console.
    InitLogging(m_strBaseDirectory + m_settings.strLogFile);
    SetLogHistory(m_upLogHistory.get());
    if (m_settings.strVersion.empty())
    {
        LogInfo("{} starting", m_settings.strName);
    }
    else
    {
        LogInfo("{} {} starting", m_settings.strName, m_settings.strVersion);
    }

    // The game and the tools share the settings: window, V-Sync, game data folder.
    if (!m_config.Load(m_strBaseDirectory + "amber.toml"))
    {
        LogWarning("Continuing with default settings");
    }
    CheckGameDataPath(m_config.GetGameDataPath());
}

CApplication::~CApplication()
{
    // Also stops passing messages to the history before it goes.
    ShutdownLogging();
}

int CApplication::Finish(int iExitCode) const
{
    LogInfo("{} exiting with code {}", m_settings.strName, iExitCode);
    return iExitCode;
}

} // namespace amber
