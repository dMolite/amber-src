/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log.hpp
 * Purpose: Logging with std::format syntax. Messages go to the SDL log (the
 *          console), once InitLogging succeeded to a log file, and to a
 *          CLogHistory if one is set.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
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

// "DEBUG", "INFO", "WARNING" or "ERROR", as written into the log file.
const char* LogLevelName(ELogLevel eLevel);

// One line of the log file, with line break:
// "     965 ms [INFO] Opened 'as.GRF'\n"
std::string FormatLogLine(std::int64_t iMilliseconds, ELogLevel eLevel, std::string_view strText);

// Opens (and truncates) the log file. strPath is UTF-8. Returns false if the
// file cannot be opened; logging to the console keeps working in that case.
bool InitLogging(const std::string& strPath);

#ifdef NDEBUG
inline constexpr bool DEBUG_BUILD = false;
#else
inline constexpr bool DEBUG_BUILD = true;
#endif

// Debug messages are always logged in debug builds; in other builds only
// while switched on here. Can be called at any time.
void SetDebugLogging(bool bEnabled);

// Closes the log file, stops passing messages to the history and restores the
// default log output.
void ShutdownLogging();

class CLogHistory;

// After InitLogging every message, also those of SDL itself, is added to
// pHistory as well. nullptr stops it. The history must outlive the logging
// or be removed first.
void SetLogHistory(CLogHistory* pHistory);

// Writes an already formatted message. Prefer the helpers below.
void LogWrite(ELogLevel eLevel, std::string_view strMessage);

// Debug messages are only logged as SetDebugLogging says.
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
