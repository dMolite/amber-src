/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    application.cpp
 * Purpose: Base folder, logging and config, see application.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/application.hpp"

#include "core/log.hpp"
#include "core/log_archive.hpp"
#include "platform/paths.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>

#include <chrono>
#include <ctime>
#include <utility>

namespace amber
{

namespace
{

// The logs of earlier runs, in the base folder, and how many of each program
// are kept there.
constexpr const char* LOG_FOLDER = "logs";
constexpr std::size_t KEPT_LOGS = 20;
// The settings of the programs and the layout files of Dear ImGui, also in the
// base folder.
constexpr const char* CONFIG_FOLDER = "cfg";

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
    : m_settings(std::move(settings)), m_strBaseDirectory(amber::GetBaseDirectory()), m_config(m_settings.eProgram)
{
    if (m_settings.uLogHistorySize > 0)
    {
        m_upLogHistory = std::make_unique<CLogHistory>(m_settings.uLogHistorySize);
    }
    // The log of the last run moves aside first; if it cannot, it is
    // overwritten as before.
    const std::string strLogPath = m_strBaseDirectory + m_settings.strLogFile;
    const SLogArchive archive = ArchiveLogFile(strLogPath, m_strBaseDirectory + LOG_FOLDER, KEPT_LOGS);
    // Without the file the messages still go to the console.
    InitLogging(strLogPath);
    SetLogHistory(m_upLogHistory.get());
    const std::string strNow =
        FormatDateTime(ToLocalTime(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now())));
    if (m_settings.strVersion.empty())
    {
        LogInfo("{} starting at {}", m_settings.strName, strNow);
    }
    else
    {
        LogInfo("{} {} starting at {}", m_settings.strName, m_settings.strVersion, strNow);
    }
    if (!archive.strError.empty())
    {
        LogWarning("Cannot keep the previous log in '{}', it was overwritten: {}", LOG_FOLDER, archive.strError);
    }
    else if (!archive.strArchivedPath.empty())
    {
        LogDebug("Previous log kept as '{}', {} older removed", archive.strArchivedPath, archive.uRemoved);
    }

    m_strConfigDirectory = m_strBaseDirectory + CONFIG_FOLDER;
    // Also succeeds if the folder is there.
    if (!SDL_CreateDirectory(m_strConfigDirectory.c_str()))
    {
        LogWarning("Cannot create the folder '{}', no settings are kept: {}", m_strConfigDirectory, SDL_GetError());
    }
    m_strConfigDirectory += m_strBaseDirectory.empty() ? '/' : m_strBaseDirectory.back();
    const EProgram eOther = m_settings.eProgram == EProgram::ENGINE ? EProgram::EXPLORER : EProgram::ENGINE;
    if (!m_config.Load(m_strConfigDirectory + GetConfigFileName(m_settings.eProgram),
                       m_strConfigDirectory + GetConfigFileName(eOther)))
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
