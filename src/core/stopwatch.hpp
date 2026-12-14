/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    stopwatch.hpp
 * Purpose: Measures how long something takes, for debug log messages such
 *          as "parsed in 15.2 ms".
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <chrono>

namespace amber
{

class CStopwatch
{
public:
    // Starts at construction.
    CStopwatch() : m_start(std::chrono::steady_clock::now())
    {
    }

    // Time since the start, in milliseconds with fractions.
    double GetMilliseconds() const
    {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_start).count();
    }

private:
    std::chrono::steady_clock::time_point m_start;
};

} // namespace amber
