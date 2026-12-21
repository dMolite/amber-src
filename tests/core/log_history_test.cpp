/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_history_test.cpp
 * Purpose: Tests of the kept log messages: taking over, capacity, clearing
 *          and adding from other threads.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/log_history.hpp"

#include <doctest/doctest.h>

#include <string>
#include <thread>
#include <vector>

using amber::CLogHistory;
using amber::ELogLevel;
using amber::SLogMessage;

namespace
{

SLogMessage MakeMessage(int iNumber)
{
    return {iNumber, ELogLevel::LEVEL_INFO, "message " + std::to_string(iNumber)};
}

} // namespace

TEST_CASE("added messages are visible only after Update")
{
    CLogHistory history(10);
    history.Add({5, ELogLevel::LEVEL_WARNING, "careful"});
    CHECK(history.Get().empty());

    CHECK(history.Update() == 1);
    REQUIRE(history.Get().size() == 1);
    CHECK(history.Get()[0].iMilliseconds == 5);
    CHECK(history.Get()[0].eLevel == ELogLevel::LEVEL_WARNING);
    CHECK(history.Get()[0].strText == "careful");

    // Nothing new.
    CHECK(history.Update() == 0);
    CHECK(history.Get().size() == 1);
}

TEST_CASE("the history keeps the newest messages up to its capacity")
{
    CLogHistory history(3);
    for (int iNumber = 1; iNumber <= 5; ++iNumber)
    {
        history.Add(MakeMessage(iNumber));
    }
    history.Update();
    REQUIRE(history.Get().size() == 3);
    CHECK(history.Get().front().strText == "message 3");
    CHECK(history.Get().back().strText == "message 5");

    // Also across several updates.
    history.Add(MakeMessage(6));
    history.Update();
    REQUIRE(history.Get().size() == 3);
    CHECK(history.Get().front().strText == "message 4");
    CHECK(history.Get().back().strText == "message 6");
}

TEST_CASE("Clear forgets the shown and the waiting messages")
{
    CLogHistory history(10);
    history.Add(MakeMessage(1));
    history.Update();
    history.Add(MakeMessage(2));

    history.Clear();
    CHECK(history.Get().empty());
    CHECK(history.Update() == 0);
    CHECK(history.Get().empty());
}

TEST_CASE("messages from other threads all arrive")
{
    constexpr int THREADS = 4;
    constexpr int MESSAGES = 250;
    CLogHistory history(THREADS * MESSAGES);
    std::vector<std::thread> threads;
    for (int iThread = 0; iThread < THREADS; ++iThread)
    {
        threads.emplace_back(
            [&history]
            {
                for (int iNumber = 0; iNumber < MESSAGES; ++iNumber)
                {
                    history.Add(MakeMessage(iNumber));
                }
            });
    }
    // Reading while the threads write.
    history.Update();
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    history.Update();
    CHECK(history.Get().size() == static_cast<std::size_t>(THREADS * MESSAGES));
}
