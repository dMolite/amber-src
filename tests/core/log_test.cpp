/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_test.cpp
 * Purpose: Tests of the log file (levels, texts, truncation, failure) and of
 *          passing the messages to a CLogHistory.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/log.hpp"
#include "core/log_history.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <string>

using amber::tests::CTemporaryFolder;
using amber::tests::ReadText;
using amber::tests::WriteText;
using amber::toolkit::PathToUtf8;

TEST_CASE("the log file holds level and text of every message")
{
    const CTemporaryFolder folder("log_levels");
    const std::filesystem::path path = folder.Get() / "amber.log";

    REQUIRE(amber::InitLogging(PathToUtf8(path)));
    amber::LogInfo("started {} times", 3);
    amber::LogWarning("careful with {}", "this");
    amber::LogError("failed: {}", 42);
    amber::ShutdownLogging();

    const std::string strText = ReadText(path);
    CHECK(strText.find("[INFO] started 3 times\n") != std::string::npos);
    CHECK(strText.find("[WARNING] careful with this\n") != std::string::npos);
    CHECK(strText.find("[ERROR] failed: 42\n") != std::string::npos);
    // Every line starts with the time since the start, in milliseconds.
    CHECK(strText.find(" ms [INFO]") != std::string::npos);
}

TEST_CASE("messages after the shutdown are not written to the file")
{
    const CTemporaryFolder folder("log_shutdown");
    const std::filesystem::path path = folder.Get() / "amber.log";

    REQUIRE(amber::InitLogging(PathToUtf8(path)));
    amber::LogInfo("before");
    amber::ShutdownLogging();
    amber::LogInfo("after");

    const std::string strText = ReadText(path);
    CHECK(strText.find("before") != std::string::npos);
    CHECK(strText.find("after") == std::string::npos);
}

TEST_CASE("the log file is emptied at the start")
{
    const CTemporaryFolder folder("log_truncate");
    const std::filesystem::path path = folder.Get() / "amber.log";
    WriteText(path, "an old line from an earlier run\n");

    REQUIRE(amber::InitLogging(PathToUtf8(path)));
    amber::LogInfo("new line");
    amber::ShutdownLogging();

    const std::string strText = ReadText(path);
    CHECK(strText.find("an old line") == std::string::npos);
    CHECK(strText.find("new line") != std::string::npos);
}

TEST_CASE("a log file which cannot be opened is reported and logging goes on")
{
    const CTemporaryFolder folder("log_failure");
    // The folder does not exist.
    CHECK_FALSE(amber::InitLogging(PathToUtf8(folder.Get() / "missing" / "amber.log")));
    amber::ShutdownLogging();

    // The folder itself is no file.
    CHECK_FALSE(amber::InitLogging(PathToUtf8(folder.Get())));
    amber::LogInfo("still works");
    amber::ShutdownLogging();
}

TEST_CASE("the level names match the log file")
{
    CHECK(std::string(amber::LogLevelName(amber::ELogLevel::LEVEL_DEBUG)) == "DEBUG");
    CHECK(std::string(amber::LogLevelName(amber::ELogLevel::LEVEL_INFO)) == "INFO");
    CHECK(std::string(amber::LogLevelName(amber::ELogLevel::LEVEL_WARNING)) == "WARNING");
    CHECK(std::string(amber::LogLevelName(amber::ELogLevel::LEVEL_ERROR)) == "ERROR");
}

TEST_CASE("a log line holds time, level and text")
{
    CHECK(amber::FormatLogLine(965, amber::ELogLevel::LEVEL_INFO, "Opened") == "     965 ms [INFO] Opened\n");
    CHECK(amber::FormatLogLine(123456789, amber::ELogLevel::LEVEL_ERROR, "") == "123456789 ms [ERROR] \n");
}

TEST_CASE("the history receives the messages until the shutdown")
{
    const CTemporaryFolder folder("log_history");
    amber::CLogHistory history(10);

    REQUIRE(amber::InitLogging(PathToUtf8(folder.Get() / "amber.log")));
    amber::SetLogHistory(&history);
    amber::LogWarning("careful with {}", "this");
    amber::LogError("failed: {}", 42);
    amber::ShutdownLogging();
    amber::LogInfo("after");

    history.Update();
    REQUIRE(history.Get().size() == 2);
    CHECK(history.Get()[0].eLevel == amber::ELogLevel::LEVEL_WARNING);
    CHECK(history.Get()[0].strText == "careful with this");
    CHECK(history.Get()[1].eLevel == amber::ELogLevel::LEVEL_ERROR);
    CHECK(history.Get()[1].strText == "failed: 42");
    CHECK(history.Get()[0].iMilliseconds <= history.Get()[1].iMilliseconds);
}

TEST_CASE("the history receives the messages also without a log file")
{
    const CTemporaryFolder folder("log_history_no_file");
    amber::CLogHistory history(10);

    // The folder itself is no file.
    CHECK_FALSE(amber::InitLogging(PathToUtf8(folder.Get())));
    amber::SetLogHistory(&history);
    amber::LogInfo("still shown");
    amber::ShutdownLogging();

    history.Update();
    REQUIRE(history.Get().size() == 1);
    CHECK(history.Get()[0].strText == "still shown");
}

TEST_CASE("a path with non-ASCII characters works")
{
    const CTemporaryFolder folder("log_umlaut");
    const std::filesystem::path subfolder = folder.Get() / std::filesystem::path(u8"Küche");
    std::filesystem::create_directories(subfolder);
    const std::filesystem::path path = subfolder / "amber.log";

    REQUIRE(amber::InitLogging(PathToUtf8(path)));
    amber::LogInfo("grüße");
    amber::ShutdownLogging();
    CHECK(ReadText(path).find("[INFO]") != std::string::npos);
}

TEST_CASE("debug messages are logged while switched on, in debug builds always")
{
    const CTemporaryFolder folder("log_debug");
    const std::filesystem::path path = folder.Get() / "amber.log";

    REQUIRE(amber::InitLogging(PathToUtf8(path)));
    amber::LogDebug("hidden at the start");
    amber::SetDebugLogging(true);
    amber::LogDebug("switched on");
    amber::SetDebugLogging(false);
    amber::LogDebug("switched off");
    amber::ShutdownLogging();

    const std::string strText = ReadText(path);
    CHECK(strText.find("[DEBUG] switched on\n") != std::string::npos);
    CHECK((strText.find("hidden at the start") != std::string::npos) == amber::DEBUG_BUILD);
    CHECK((strText.find("switched off") != std::string::npos) == amber::DEBUG_BUILD);
}
