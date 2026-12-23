/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_history.cpp
 * Purpose: The kept log messages, see log_history.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/log_history.hpp"

#include <utility>

namespace amber
{

CLogHistory::CLogHistory(std::size_t uCapacity) : m_uCapacity(uCapacity)
{
}

void CLogHistory::Add(SLogMessage message)
{
    const std::lock_guard<std::mutex> lock(m_pendingMutex);
    m_pending.push_back(std::move(message));
    // Messages nobody reads must not pile up without end.
    if (m_pending.size() > m_uCapacity)
    {
        m_pending.pop_front();
    }
}

std::size_t CLogHistory::Update()
{
    std::deque<SLogMessage> taken;
    {
        const std::lock_guard<std::mutex> lock(m_pendingMutex);
        taken.swap(m_pending);
    }
    for (SLogMessage& message : taken)
    {
        m_messages.push_back(std::move(message));
    }
    while (m_messages.size() > m_uCapacity)
    {
        m_messages.pop_front();
    }
    return taken.size();
}

void CLogHistory::Clear()
{
    {
        const std::lock_guard<std::mutex> lock(m_pendingMutex);
        m_pending.clear();
    }
    m_messages.clear();
}

} // namespace amber
