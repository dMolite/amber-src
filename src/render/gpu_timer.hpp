/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    gpu_timer.hpp
 * Purpose: Measures how long the graphics card works on the commands between
 *          Begin and End, with timer queries that are read frames later, so
 *          that the processor never waits for the card.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/gl_name.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace amber
{

// Owns its queries, so it must not outlive the OpenGL context. Only one
// timer may run at a time: OpenGL measures one stretch of time at once.
class CGpuTimer
{
public:
    // strName labels the queries for graphics debuggers.
    explicit CGpuTimer(std::string strName);

    // Starts measuring; the queries are made at the first call. While the card
    // has not finished the stretches of all earlier frames yet, this frame is
    // left out.
    void Begin();

    // Ends the stretch begun with Begin.
    void End();

    // The next result the card has finished, oldest first, in milliseconds.
    // Returns false while none is ready.
    bool TakeResult(double& dMilliseconds);

private:
    // Results arrive one or two frames late; three keep measuring every frame.
    static constexpr std::size_t QUERY_COUNT = 3;

    std::string m_strName;
    std::array<CGlName<&DeleteGlQuery>, QUERY_COUNT> m_aQueries;
    // The oldest query that was ended and not read yet, and how many are.
    std::size_t m_uOldest = 0;
    std::size_t m_uPending = 0;
    bool m_bRunning = false;
};

} // namespace amber
