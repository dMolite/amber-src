/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_archive.cpp
 * Purpose: Keeping the logs of earlier runs, see log_archive.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/log_archive.hpp"

#include "toolkit/files.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <format>
#include <system_error>
#include <utility>
#include <vector>

namespace amber
{

namespace
{

// '#' stands for a digit; the time part of ArchivedLogName.
constexpr std::string_view TIME_PATTERN = "####-##-##_##-##-##";
constexpr std::string_view LOG_EXTENSION = ".log";

bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

// Deletes the oldest kept logs of strProgram in folder until uKeep are left.
// Returns how many went.
std::size_t RemoveOldLogs(const std::filesystem::path& folder, std::string_view strProgram, std::size_t uKeep)
{
    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> vecLogs;
    std::error_code error;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder, error))
    {
        std::error_code entryError;
        if (!entry.is_regular_file(entryError) ||
            !IsArchivedLogOf(toolkit::PathToUtf8(entry.path().filename()), strProgram))
        {
            continue;
        }
        const std::filesystem::file_time_type writeTime = entry.last_write_time(entryError);
        if (!entryError)
        {
            vecLogs.emplace_back(writeTime, entry.path());
        }
    }
    if (vecLogs.size() <= uKeep)
    {
        return 0;
    }
    // Newest first; the name decides between logs of the same time.
    std::ranges::sort(vecLogs, std::ranges::greater());
    std::size_t uRemoved = 0;
    for (std::size_t uLog = uKeep; uLog < vecLogs.size(); ++uLog)
    {
        if (std::filesystem::remove(vecLogs[uLog].second, error))
        {
            ++uRemoved;
        }
    }
    return uRemoved;
}

} // namespace

std::tm ToLocalTime(std::time_t time)
{
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &time);
#else
    localtime_r(&time, &local);
#endif
    return local;
}

std::string FormatDateTime(const std::tm& time)
{
    return std::format("{:04}-{:02}-{:02} {:02}:{:02}:{:02}", time.tm_year + 1900, time.tm_mon + 1, time.tm_mday,
                       time.tm_hour, time.tm_min, time.tm_sec);
}

std::string ArchivedLogName(std::string_view strProgram, const std::tm& time)
{
    return std::format("{}_{:04}-{:02}-{:02}_{:02}-{:02}-{:02}{}", strProgram, time.tm_year + 1900, time.tm_mon + 1,
                       time.tm_mday, time.tm_hour, time.tm_min, time.tm_sec, LOG_EXTENSION);
}

bool IsArchivedLogOf(std::string_view strFileName, std::string_view strProgram)
{
    if (!strFileName.starts_with(strProgram) || !strFileName.ends_with(LOG_EXTENSION))
    {
        return false;
    }
    strFileName.remove_prefix(strProgram.size());
    strFileName.remove_suffix(LOG_EXTENSION.size());
    if (!strFileName.starts_with('_') || strFileName.size() < 1 + TIME_PATTERN.size())
    {
        return false;
    }
    strFileName.remove_prefix(1);
    for (std::size_t uChar = 0; uChar < TIME_PATTERN.size(); ++uChar)
    {
        const bool bDigit = IsDigit(strFileName[uChar]);
        if (TIME_PATTERN[uChar] == '#' ? !bDigit : strFileName[uChar] != TIME_PATTERN[uChar])
        {
            return false;
        }
    }
    // Nothing more, or "-" and a number.
    std::string_view strCount = strFileName.substr(TIME_PATTERN.size());
    if (strCount.empty())
    {
        return true;
    }
    if (!strCount.starts_with('-') || strCount.size() < 2)
    {
        return false;
    }
    strCount.remove_prefix(1);
    return std::ranges::all_of(strCount, IsDigit);
}

SLogArchive ArchiveLogFile(const std::string& strLogPath, const std::string& strFolder, std::size_t uKeep)
{
    SLogArchive result;
    const std::filesystem::path logPath = toolkit::PathFromUtf8(strLogPath);
    std::error_code error;
    if (!std::filesystem::is_regular_file(logPath, error))
    {
        return result;
    }
    const std::filesystem::file_time_type writeTime = std::filesystem::last_write_time(logPath, error);
    if (error)
    {
        result.strError = error.message();
        return result;
    }
    const std::time_t time =
        std::chrono::system_clock::to_time_t(std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            std::chrono::clock_cast<std::chrono::system_clock>(writeTime)));

    const std::filesystem::path folder = toolkit::PathFromUtf8(strFolder);
    std::filesystem::create_directories(folder, error);
    if (error)
    {
        result.strError = error.message();
        return result;
    }
    const std::string strProgram = toolkit::PathToUtf8(logPath.stem());
    const std::string strName = ArchivedLogName(strProgram, ToLocalTime(time));
    std::filesystem::path target = folder / toolkit::PathFromUtf8(strName);
    const std::string_view strBase = std::string_view(strName).substr(0, strName.size() - LOG_EXTENSION.size());
    for (int iCount = 2; std::filesystem::exists(target, error); ++iCount)
    {
        target = folder / toolkit::PathFromUtf8(std::format("{}-{}{}", strBase, iCount, LOG_EXTENSION));
    }
    std::filesystem::rename(logPath, target, error);
    if (error)
    {
        result.strError = error.message();
        return result;
    }
    result.strArchivedPath = toolkit::PathToUtf8(target);
    result.uRemoved = RemoveOldLogs(folder, strProgram, uKeep);
    return result;
}

} // namespace amber
