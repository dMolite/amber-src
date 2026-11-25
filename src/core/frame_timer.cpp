/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    frame_timer.cpp
 * Purpose: Fixed time step accumulator.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/frame_timer.hpp"

#include <algorithm>

namespace amber
{

void CFrameTimer::AddFrameTime(double dSeconds)
{
    m_dAccumulator += std::clamp(dSeconds, 0.0, MAX_FRAME_SECONDS);
}

bool CFrameTimer::ConsumeTick()
{
    if (m_dAccumulator < TICK_SECONDS)
    {
        return false;
    }
    m_dAccumulator -= TICK_SECONDS;
    return true;
}

} // namespace amber
