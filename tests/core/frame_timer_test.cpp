/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    frame_timer_test.cpp
 * Purpose: Tests of the fixed time step accumulator.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/frame_timer.hpp"

#include <doctest/doctest.h>

namespace
{

int CountTicks(amber::CFrameTimer& timer)
{
    int iCount = 0;
    while (timer.ConsumeTick())
    {
        ++iCount;
    }
    return iCount;
}

} // namespace

TEST_CASE("frame timer keeps the rest of a frame")
{
    amber::CFrameTimer timer;
    timer.AddFrameTime(amber::CFrameTimer::TICK_SECONDS * 0.5);
    CHECK(CountTicks(timer) == 0);
    CHECK(timer.GetAlpha() == doctest::Approx(0.5));

    timer.AddFrameTime(amber::CFrameTimer::TICK_SECONDS * 0.75);
    CHECK(CountTicks(timer) == 1);
    CHECK(timer.GetAlpha() == doctest::Approx(0.25));
}

TEST_CASE("frame timer cuts off long frames and ignores negative ones")
{
    amber::CFrameTimer hang;
    hang.AddFrameTime(10.0);
    const int iTicks = CountTicks(hang);
    // 0.25 s are 15 steps, rounding may leave the last one just short.
    CHECK(iTicks >= 14);
    CHECK(iTicks <= 15);

    amber::CFrameTimer negative;
    negative.AddFrameTime(-1.0);
    CHECK(CountTicks(negative) == 0);
    CHECK(negative.GetAlpha() == 0.0);
}

TEST_CASE("frame timer produces 60 steps per second at 144 frames per second")
{
    amber::CFrameTimer timer;
    int iTicks = 0;
    for (int i = 0; i < 1440; ++i)
    {
        timer.AddFrameTime(1.0 / 144.0);
        iTicks += CountTicks(timer);
    }
    CHECK(iTicks >= 599);
    CHECK(iTicks <= 600);
}
