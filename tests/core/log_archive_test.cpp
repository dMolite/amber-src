/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_archive_test.cpp
 * Purpose: Tests of keeping the logs of earlier runs: names, moving the old
 *          log aside, name clashes and removing the oldest.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/log_archive.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <ctime>
#include <filesystem>
#include <string>

using amber::tests::CTemporaryFolder;
using amber::tests::ReadText;
using amber::tests::WriteText;
using amber::toolkit::PathToUtf8;

namespace
{

// A file with the given time of its last write, in seconds since 1970.
void WriteLog(const std::filesystem::path& path, const std::string& strText, std::time_t time)
{
    WriteText(path, strText);
    std::filesystem::last_write_time(
        path, std::chrono::clock_cast<std::chrono::file_clock>(std::chrono::sys_seconds(std::chrono::seconds(time))));
}

// The name ArchiveLogFile gives a log of "amber" written at time.
std::string NameAt(std::time_t time)
{
    return amber::ArchivedLogName("amber", amber::ToLocalTime(time));
}

// 2026-12-16 at noon UTC, far from midnight in every time zone that matters.
constexpr std::time_t SOME_TIME = 1797422400;

} // namespace

TEST_CASE("kept logs are named by program, date and time")
{
    std::tm time{};
    time.tm_year = 2026 - 1900;
    time.tm_mon = 11;
    time.tm_mday = 16;
    time.tm_hour = 1;
    time.tm_min = 42;
    time.tm_sec = 10;
    CHECK(amber::ArchivedLogName("amber", time) == "amber_2026-12-16_01-42-10.log");
    CHECK(amber::FormatDateTime(time) == "2026-12-16 01:42:10");
}

TEST_CASE("only the kept logs of the program itself count")
{
    CHECK(amber::IsArchivedLogOf("amber_2026-12-16_01-42-10.log", "amber"));
    CHECK(amber::IsArchivedLogOf("amber_2026-12-16_01-42-10-2.log", "amber"));
    CHECK(amber::IsArchivedLogOf("amber_2026-12-16_01-42-10-13.log", "amber"));
    CHECK(amber::IsArchivedLogOf("amber_explorer_2026-12-16_01-42-10.log", "amber_explorer"));

    CHECK_FALSE(amber::IsArchivedLogOf("amber_explorer_2026-12-16_01-42-10.log", "amber"));
    CHECK_FALSE(amber::IsArchivedLogOf("amber.log", "amber"));
    CHECK_FALSE(amber::IsArchivedLogOf("amber_2026-12-16_01-42-10.txt", "amber"));
    CHECK_FALSE(amber::IsArchivedLogOf("amber_2026-12-16_01-42-1x.log", "amber"));
    CHECK_FALSE(amber::IsArchivedLogOf("amber_2026-12-16_01-42-10-.log", "amber"));
    CHECK_FALSE(amber::IsArchivedLogOf("amber_2026-12-16_01-42-10-a.log", "amber"));
    CHECK_FALSE(amber::IsArchivedLogOf("amber_2026-12-16.log", "amber"));
}

TEST_CASE("without a log there is nothing to keep")
{
    const CTemporaryFolder folder("log_archive_none");
    const std::filesystem::path logs = folder.Get() / "logs";

    const amber::SLogArchive archive =
        amber::ArchiveLogFile(PathToUtf8(folder.Get() / "amber.log"), PathToUtf8(logs), 20);

    CHECK(archive.strArchivedPath.empty());
    CHECK(archive.strError.empty());
    CHECK_FALSE(std::filesystem::exists(logs));
}

TEST_CASE("the old log moves into the folder, named after its last write")
{
    const CTemporaryFolder folder("log_archive_move");
    const std::filesystem::path log = folder.Get() / "amber.log";
    const std::filesystem::path logs = folder.Get() / "logs";
    WriteLog(log, "last run\n", SOME_TIME);

    const amber::SLogArchive archive = amber::ArchiveLogFile(PathToUtf8(log), PathToUtf8(logs), 20);

    CHECK(archive.strError.empty());
    CHECK(archive.uRemoved == 0);
    CHECK_FALSE(std::filesystem::exists(log));
    const std::filesystem::path kept = logs / NameAt(SOME_TIME);
    CHECK(archive.strArchivedPath == PathToUtf8(kept));
    CHECK(ReadText(kept) == "last run\n");
}

TEST_CASE("a second log of the same second gets a number")
{
    const CTemporaryFolder folder("log_archive_clash");
    const std::filesystem::path log = folder.Get() / "amber.log";
    const std::filesystem::path logs = folder.Get() / "logs";

    WriteLog(log, "first\n", SOME_TIME);
    amber::ArchiveLogFile(PathToUtf8(log), PathToUtf8(logs), 20);
    WriteLog(log, "second\n", SOME_TIME);
    const amber::SLogArchive archive = amber::ArchiveLogFile(PathToUtf8(log), PathToUtf8(logs), 20);
    WriteLog(log, "third\n", SOME_TIME);
    amber::ArchiveLogFile(PathToUtf8(log), PathToUtf8(logs), 20);

    const std::string strName = NameAt(SOME_TIME);
    const std::string strBase = strName.substr(0, strName.size() - 4);
    CHECK(ReadText(logs / strName) == "first\n");
    CHECK(archive.strArchivedPath == PathToUtf8(logs / (strBase + "-2.log")));
    CHECK(ReadText(logs / (strBase + "-2.log")) == "second\n");
    CHECK(ReadText(logs / (strBase + "-3.log")) == "third\n");
}

TEST_CASE("only the newest kept logs of the program stay")
{
    const CTemporaryFolder folder("log_archive_limit");
    const std::filesystem::path log = folder.Get() / "amber.log";
    const std::filesystem::path logs = folder.Get() / "logs";
    std::filesystem::create_directories(logs);
    constexpr std::time_t HOUR = 3600;
    WriteLog(logs / NameAt(SOME_TIME - (3 * HOUR)), "oldest\n", SOME_TIME - (3 * HOUR));
    WriteLog(logs / NameAt(SOME_TIME - (2 * HOUR)), "older\n", SOME_TIME - (2 * HOUR));
    WriteLog(logs / NameAt(SOME_TIME - HOUR), "old\n", SOME_TIME - HOUR);
    // Neither the logs of another program nor other files count.
    const std::filesystem::path explorer = logs / "amber_explorer_2000-01-01_00-00-00.log";
    const std::filesystem::path note = logs / "note.txt";
    WriteLog(explorer, "explorer\n", 0);
    WriteLog(note, "note\n", 0);
    WriteLog(log, "last run\n", SOME_TIME);

    const amber::SLogArchive archive = amber::ArchiveLogFile(PathToUtf8(log), PathToUtf8(logs), 2);

    CHECK(archive.uRemoved == 2);
    CHECK(std::filesystem::exists(logs / NameAt(SOME_TIME)));
    CHECK(std::filesystem::exists(logs / NameAt(SOME_TIME - HOUR)));
    CHECK_FALSE(std::filesystem::exists(logs / NameAt(SOME_TIME - (2 * HOUR))));
    CHECK_FALSE(std::filesystem::exists(logs / NameAt(SOME_TIME - (3 * HOUR))));
    CHECK(std::filesystem::exists(explorer));
    CHECK(std::filesystem::exists(note));
}
