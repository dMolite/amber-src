/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    stopwatch_test.cpp
 * Purpose: Tests of the stopwatch for debug timings.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/stopwatch.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <thread>

TEST_CASE("the stopwatch counts the time since its start")
{
    const amber::CStopwatch stopwatch;
    const double dStart = stopwatch.GetMilliseconds();
    CHECK(dStart >= 0.0);

    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const double dLater = stopwatch.GetMilliseconds();
    // Sleeping lasts at least as long as asked, never shorter.
    CHECK(dLater >= 20.0);
    CHECK(dLater > dStart);
}
