/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log.hpp
 * Purpose: Logging with std::format syntax. Messages go to the SDL log (the
 *          console) and, once InitLogging succeeded, to a log file.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace amber
{

enum class ELogLevel
{
    LEVEL_DEBUG,
    LEVEL_INFO,
    LEVEL_WARNING,
    LEVEL_ERROR,
};

// Opens (and truncates) the log file. strPath is UTF-8. Returns false if the
// file cannot be opened; logging to the console keeps working in that case.
bool InitLogging(const std::string& strPath);

// Closes the log file and restores the default log output.
void ShutdownLogging();

// Writes an already formatted message. Prefer the helpers below.
void LogWrite(ELogLevel eLevel, std::string_view strMessage);

// Debug messages are only shown in debug builds.
template <typename... TArgs> void LogDebug(std::format_string<TArgs...> strFormat, TArgs&&... args)
{
    LogWrite(ELogLevel::LEVEL_DEBUG, std::format(strFormat, std::forward<TArgs>(args)...));
}

template <typename... TArgs> void LogInfo(std::format_string<TArgs...> strFormat, TArgs&&... args)
{
    LogWrite(ELogLevel::LEVEL_INFO, std::format(strFormat, std::forward<TArgs>(args)...));
}

template <typename... TArgs> void LogWarning(std::format_string<TArgs...> strFormat, TArgs&&... args)
{
    LogWrite(ELogLevel::LEVEL_WARNING, std::format(strFormat, std::forward<TArgs>(args)...));
}

template <typename... TArgs> void LogError(std::format_string<TArgs...> strFormat, TArgs&&... args)
{
    LogWrite(ELogLevel::LEVEL_ERROR, std::format(strFormat, std::forward<TArgs>(args)...));
}

} // namespace amber
