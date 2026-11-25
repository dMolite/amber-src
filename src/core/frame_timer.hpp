/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    frame_timer.hpp
 * Purpose: Turns variable frame times into fixed simulation steps. Pure
 *          arithmetic without a clock, so it can be tested in isolation.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

namespace amber
{

class CFrameTimer
{
public:
    // Length of one simulation step.
    static constexpr double TICK_SECONDS = 1.0 / 60.0;
    // Longer frames (hangs, breakpoints) are cut off, otherwise the simulation
    // would try to catch up with ever more steps per frame.
    static constexpr double MAX_FRAME_SECONDS = 0.25;

    // Call once per frame with the time that passed since the previous frame.
    void AddFrameTime(double dSeconds);

    // Returns true while another simulation step is due and accounts for it.
    bool ConsumeTick();

    // Position between the last and the next step, from 0 to below 1. Used to
    // interpolate when rendering. Valid after all due ticks were consumed.
    double GetAlpha() const
    {
        return m_dAccumulator / TICK_SECONDS;
    }

private:
    double m_dAccumulator = 0.0;
};

} // namespace amber
