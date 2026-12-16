/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_archive.hpp
 * Purpose: Keeps the log files of earlier runs: before a program opens its
 *          log again, the old one moves into a folder of its own, named after
 *          the time of its last line, and only the newest few are kept there.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <ctime>
#include <string>
#include <string_view>

namespace amber
{

// The local time of a point in time.
std::tm ToLocalTime(std::time_t time);

// "2026-12-16 01:42:10", as the first line of the log names its start.
std::string FormatDateTime(const std::tm& time);

// The name a kept log gets, such as "amber_2026-12-16_01-42-10.log" for the
// program "amber" (the name of its log file without ".log").
std::string ArchivedLogName(std::string_view strProgram, const std::tm& time);

// Whether strFileName is a kept log of strProgram, also with the "-2" that
// tells apart two from the same second. The logs of "amber_explorer" do not
// count for "amber".
bool IsArchivedLogOf(std::string_view strFileName, std::string_view strProgram);

struct SLogArchive
{
    // UTF-8 path of the kept log; empty if there was no log to keep.
    std::string strArchivedPath;
    // Why the log could not be kept; empty on success.
    std::string strError;
    // Older kept logs of the program that were deleted.
    std::size_t uRemoved = 0;
};

// Moves the log file at strLogPath, if there is one, into strFolder (made if
// needed) under ArchivedLogName with the time of its last write; "-2", "-3"
// and so on are added if the name is taken. Then deletes the oldest kept logs
// of the same program until uKeep are left. Paths are UTF-8. Runs before the
// logging starts, so it reports in the result instead of the log.
SLogArchive ArchiveLogFile(const std::string& strLogPath, const std::string& strFolder, std::size_t uKeep);

} // namespace amber
