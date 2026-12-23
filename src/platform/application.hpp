/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    application.hpp
 * Purpose: What every program of Amber Render starts with and stops last:
 *          the base folder, logging and the config.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/config.hpp"
#include "core/log_history.hpp"

#include <cstddef>
#include <memory>
#include <string>

namespace amber
{

struct SApplicationSettings
{
    // For the first and the last line of the log, such as "Amber Render".
    std::string strName;
    // Added to the name in the first line; may be empty.
    std::string strVersion;
    // Name of the log file in the base folder.
    std::string strLogFile;
    // Whose settings are loaded.
    EProgram eProgram = EProgram::ENGINE;
    // Messages kept for a log panel, 0 for none; the log file holds all.
    std::size_t uLogHistorySize = 0;
};

// Create it first in main and let it go last: everything else may log while
// it lives. The log of the run before is kept in the folder logs/ beside the
// log file (log_archive.hpp). Can be neither copied nor moved.
class CApplication
{
public:
    // Starts logging into the base folder, writes the first line, loads the
    // settings of the program from the folder cfg there (the defaults if that
    // fails) and checks the game data folder they name.
    explicit CApplication(SApplicationSettings settings);
    // Stops logging.
    ~CApplication();

    CApplication(const CApplication&) = delete;
    CApplication& operator=(const CApplication&) = delete;
    CApplication(CApplication&&) = delete;
    CApplication& operator=(CApplication&&) = delete;

    // Folder of the executable, with trailing separator; empty means the
    // working directory.
    const std::string& GetBaseDirectory() const
    {
        return m_strBaseDirectory;
    }

    // Folder of the settings, with trailing separator.
    const std::string& GetConfigDirectory() const
    {
        return m_strConfigDirectory;
    }

    CConfig& GetConfig()
    {
        return m_config;
    }

    // nullptr without a history.
    CLogHistory* GetLogHistory()
    {
        return m_upLogHistory.get();
    }

    // Writes the last line of the log and returns iExitCode, for main.
    int Finish(int iExitCode) const;

private:
    SApplicationSettings m_settings;
    std::string m_strBaseDirectory;
    // Before the logging starts, as it may already add to it.
    std::unique_ptr<CLogHistory> m_upLogHistory;
    CConfig m_config;
    std::string m_strConfigDirectory;
};

} // namespace amber
