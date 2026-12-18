/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    frame_statistics.hpp
 * Purpose: Collects the times of many frames and sums them up as average,
 *          99th percentile and maximum, and writes such a sum as text. Pure
 *          arithmetic without a clock, so it can be tested in isolation.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace amber
{

// The times of a stretch of frames, in milliseconds. All 0 without frames.
struct SFrameTimes
{
    std::size_t uCount = 0;
    double dAverage = 0.0;
    // 99 of 100 frames took at most this long; the one slow frame in a hundred
    // is what the eye sees as a stutter.
    double dHigh = 0.0;
    double dMax = 0.0;
};

// "1.25 / 2.50 / 3.75": average, 99 % and maximum with two decimals.
std::string FormatTimes(const SFrameTimes& times);

class CFrameStatistics
{
public:
    // Adds the time of one frame, in milliseconds.
    void Add(double dMilliseconds);

    // Sums up the times added since the last Clear.
    SFrameTimes Summarize() const;

    void Clear();

private:
    std::vector<double> m_vecTimes;
};

} // namespace amber
