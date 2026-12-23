/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log.cpp
 * Purpose: Implementation of the logging functions on top of the SDL log.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/log.hpp"

#include "core/log_history.hpp"

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <cstdint>

namespace amber
{

namespace
{

SDL_IOStream* g_pLogFile = nullptr;
// Set and read on different threads.
std::atomic<CLogHistory*> g_pHistory = nullptr;
// Own clock for the timestamps, because SDL_Quit resets SDL_GetTicks.
std::chrono::steady_clock::time_point g_startTime;

SDL_LogPriority ToSdlPriority(ELogLevel eLevel)
{
    switch (eLevel)
    {
        case ELogLevel::LEVEL_DEBUG:
            return SDL_LOG_PRIORITY_DEBUG;
        case ELogLevel::LEVEL_INFO:
            return SDL_LOG_PRIORITY_INFO;
        case ELogLevel::LEVEL_WARNING:
            return SDL_LOG_PRIORITY_WARN;
        case ELogLevel::LEVEL_ERROR:
            return SDL_LOG_PRIORITY_ERROR;
    }
    return SDL_LOG_PRIORITY_INFO;
}

// Messages of SDL itself use all priorities of SDL.
ELogLevel FromSdlPriority(SDL_LogPriority ePriority)
{
    switch (ePriority)
    {
        case SDL_LOG_PRIORITY_WARN:
            return ELogLevel::LEVEL_WARNING;
        case SDL_LOG_PRIORITY_ERROR:
        case SDL_LOG_PRIORITY_CRITICAL:
            return ELogLevel::LEVEL_ERROR;
        case SDL_LOG_PRIORITY_INFO:
            return ELogLevel::LEVEL_INFO;
        default:
            return ELogLevel::LEVEL_DEBUG;
    }
}

// Also receives messages from SDL itself, so they end up in the file too.
// SDL serializes calls to the output function, no extra locking needed.
void SDLCALL LogOutput(void* /*pUserData*/, int iCategory, SDL_LogPriority ePriority, const char* szMessage)
{
    const ELogLevel eLevel = FromSdlPriority(ePriority);
    const std::int64_t iMilliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_startTime).count();
    if (g_pLogFile != nullptr)
    {
        const std::string strLine = FormatLogLine(iMilliseconds, eLevel, szMessage);
        SDL_WriteIO(g_pLogFile, strLine.data(), strLine.size());
        // Every line reaches the system at once, so the log is complete even
        // after a crash. SDL has no buffer of its own on Windows; flushing would
        // wait for the disk there, which can take 20 ms.
#ifndef SDL_PLATFORM_WINDOWS
        SDL_FlushIO(g_pLogFile);
#endif
    }
    if (CLogHistory* pHistory = g_pHistory.load())
    {
        pHistory->Add({iMilliseconds, eLevel, szMessage});
    }
    SDL_GetDefaultLogOutputFunction()(nullptr, iCategory, ePriority, szMessage);
}

} // namespace

const char* LogLevelName(ELogLevel eLevel)
{
    switch (eLevel)
    {
        case ELogLevel::LEVEL_DEBUG:
            return "DEBUG";
        case ELogLevel::LEVEL_INFO:
            return "INFO";
        case ELogLevel::LEVEL_WARNING:
            return "WARNING";
        case ELogLevel::LEVEL_ERROR:
            return "ERROR";
    }
    return "INFO";
}

std::string FormatLogLine(std::int64_t iMilliseconds, ELogLevel eLevel, std::string_view strText)
{
    return std::format("{:>8} ms [{}] {}\n", iMilliseconds, LogLevelName(eLevel), strText);
}

void SetDebugLogging(bool bEnabled)
{
    SDL_SetLogPriority(SDL_LOG_CATEGORY_APPLICATION,
                       bEnabled || DEBUG_BUILD ? SDL_LOG_PRIORITY_DEBUG : SDL_LOG_PRIORITY_INFO);
}

bool InitLogging(const std::string& strPath)
{
    SetDebugLogging(false);

    g_startTime = std::chrono::steady_clock::now();
    // Also without a file, so that the history receives the messages.
    SDL_SetLogOutputFunction(LogOutput, nullptr);
    g_pLogFile = SDL_IOFromFile(strPath.c_str(), "w");
    if (g_pLogFile == nullptr)
    {
        LogWarning("Cannot open log file '{}': {}", strPath, SDL_GetError());
        return false;
    }
    return true;
}

void SetLogHistory(CLogHistory* pHistory)
{
    g_pHistory.store(pHistory);
}

void ShutdownLogging()
{
    g_pHistory.store(nullptr);
    SDL_SetLogOutputFunction(SDL_GetDefaultLogOutputFunction(), nullptr);
    if (g_pLogFile != nullptr)
    {
        SDL_CloseIO(g_pLogFile);
        g_pLogFile = nullptr;
    }
}

void LogWrite(ELogLevel eLevel, std::string_view strMessage)
{
    SDL_LogMessage(SDL_LOG_CATEGORY_APPLICATION, ToSdlPriority(eLevel), "%.*s", static_cast<int>(strMessage.size()),
                   strMessage.data());
}

} // namespace amber
