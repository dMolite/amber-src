/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    frame_statistics.cpp
 * Purpose: Average, 99th percentile and maximum of frame times.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/frame_statistics.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <numeric>

namespace amber
{

namespace
{

constexpr std::size_t HIGH_PERCENT = 99;
constexpr std::size_t ALL_PERCENT = 100;

} // namespace

std::string FormatTimes(const SFrameTimes& times)
{
    return std::format("{:.2f} / {:.2f} / {:.2f}", times.dAverage, times.dHigh, times.dMax);
}

void CFrameStatistics::Add(double dMilliseconds)
{
    m_vecTimes.push_back(dMilliseconds);
}

SFrameTimes CFrameStatistics::Summarize() const
{
    SFrameTimes times;
    times.uCount = m_vecTimes.size();
    if (m_vecTimes.empty())
    {
        return times;
    }
    times.dAverage = std::accumulate(m_vecTimes.begin(), m_vecTimes.end(), 0.0) / static_cast<double>(times.uCount);
    times.dMax = *std::max_element(m_vecTimes.begin(), m_vecTimes.end());

    // The nearest rank: the smallest time that at least 99 percent of the
    // frames do not exceed.
    const std::size_t uRank = ((times.uCount * HIGH_PERCENT) + ALL_PERCENT - 1) / ALL_PERCENT;
    std::vector<double> vecSorted = m_vecTimes;
    const auto itHigh = std::next(vecSorted.begin(), static_cast<std::ptrdiff_t>(uRank - 1));
    std::nth_element(vecSorted.begin(), itHigh, vecSorted.end());
    times.dHigh = *itHigh;
    return times;
}

void CFrameStatistics::Clear()
{
    m_vecTimes.clear();
}

} // namespace amber
