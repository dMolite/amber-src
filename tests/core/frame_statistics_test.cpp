/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    frame_statistics_test.cpp
 * Purpose: Tests of the summary of frame times.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/frame_statistics.hpp"

#include <doctest/doctest.h>

TEST_CASE("frame statistics are empty without frames")
{
    const amber::CFrameStatistics statistics;
    const amber::SFrameTimes times = statistics.Summarize();
    CHECK(times.uCount == 0);
    CHECK(times.dAverage == 0.0);
    CHECK(times.dHigh == 0.0);
    CHECK(times.dMax == 0.0);
}

TEST_CASE("frame statistics sum up average, 99th percentile and maximum")
{
    amber::CFrameStatistics statistics;
    // 1 to 200 ms in a mixed order: 99 percent of 200 frames are 198 frames,
    // so the 198th smallest time counts.
    for (int i = 0; i < 200; ++i)
    {
        statistics.Add(static_cast<double>(((i * 77) % 200) + 1));
    }
    const amber::SFrameTimes times = statistics.Summarize();
    CHECK(times.uCount == 200);
    CHECK(times.dAverage == doctest::Approx(100.5));
    CHECK(times.dHigh == 198.0);
    CHECK(times.dMax == 200.0);
}

TEST_CASE("frame statistics take the slowest frame as 99th percentile below 100 frames")
{
    amber::CFrameStatistics statistics;
    statistics.Add(2.0);
    statistics.Add(8.0);
    statistics.Add(4.0);
    const amber::SFrameTimes times = statistics.Summarize();
    CHECK(times.dAverage == doctest::Approx(14.0 / 3.0));
    CHECK(times.dHigh == 8.0);
    CHECK(times.dMax == 8.0);
}

TEST_CASE("frame statistics start again after Clear")
{
    amber::CFrameStatistics statistics;
    statistics.Add(50.0);
    statistics.Clear();
    statistics.Add(5.0);
    const amber::SFrameTimes times = statistics.Summarize();
    CHECK(times.uCount == 1);
    CHECK(times.dMax == 5.0);
}

TEST_CASE("frame times are written as average / 99 % / maximum")
{
    const amber::SFrameTimes times{.uCount = 3, .dAverage = 1.254, .dHigh = 2.5, .dMax = 13.0};
    CHECK(amber::FormatTimes(times) == "1.25 / 2.50 / 13.00");
}
