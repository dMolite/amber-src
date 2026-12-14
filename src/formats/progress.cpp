/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    progress.cpp
 * Purpose: How far a long task has come, see progress.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/progress.hpp"

#include <algorithm>
#include <utility>

namespace amber::formats
{

void CProgress::Start(std::size_t uStepCount)
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    m_uStep = 0;
    m_uStepCount = uStepCount;
    m_strStep.clear();
    m_strPart.clear();
    m_uTotal = 0;
    m_eUnit = EProgressUnit::ITEMS;
    m_flShown = 0.0F;
    m_uDone.store(0, std::memory_order_relaxed);
    m_bCanceled.store(false, std::memory_order_relaxed);
}

void CProgress::BeginStep(std::string strText)
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    ++m_uStep;
    m_strStep = std::move(strText);
    m_strPart.clear();
    m_uTotal = 0;
    m_eUnit = EProgressUnit::ITEMS;
    m_uDone.store(0, std::memory_order_relaxed);
}

void CProgress::BeginPart(std::string strText, std::uint64_t uTotal, EProgressUnit eUnit)
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    m_strPart = std::move(strText);
    m_uTotal = uTotal;
    m_eUnit = eUnit;
    m_uDone.store(0, std::memory_order_relaxed);
}

void CProgress::SetTotal(std::uint64_t uTotal)
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    m_uTotal = uTotal;
}

SProgressState CProgress::GetState() const
{
    const std::lock_guard<std::mutex> lock(m_mutex);
    SProgressState state;
    state.uStep = m_uStep;
    state.uStepCount = m_uStepCount;
    state.strStep = m_strStep;
    state.strPart = m_strPart;
    state.uDone = m_uDone.load(std::memory_order_relaxed);
    state.uTotal = m_uTotal;
    state.eUnit = m_eUnit;
    if (m_uStepCount != 0 && m_uStep != 0)
    {
        const double dPart =
            m_uTotal != 0 ? std::min(1.0, static_cast<double>(state.uDone) / static_cast<double>(m_uTotal)) : 0.0;
        const double dFraction = (static_cast<double>(m_uStep - 1) + dPart) / static_cast<double>(m_uStepCount);
        m_flShown = std::max(m_flShown, static_cast<float>(std::min(1.0, dFraction)));
    }
    state.flFraction = m_flShown;
    return state;
}

} // namespace amber::formats
