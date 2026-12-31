/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text_queue.cpp
 * Purpose: The time of the texts, see text_queue.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/text_queue.hpp"

#include <utility>

namespace amber
{

void CTextQueue::Add(SEntry entry)
{
    m_entries.push_back(std::move(entry));
}

void CTextQueue::Remove(std::uint64_t uOwner)
{
    if (m_bShown && m_entries.front().uOwner == uOwner)
    {
        m_bShown = false;
        m_strShown.clear();
    }
    std::erase_if(m_entries, [uOwner](const SEntry& entry) { return entry.uOwner == uOwner; });
}

void CTextQueue::Update(double dSeconds)
{
    if (!m_bShown)
    {
        if (m_entries.empty())
        {
            return;
        }
        m_dSecondsLeft = m_entries.front().dSeconds;
    }
    else
    {
        m_dSecondsLeft -= dSeconds;
    }
    // What a text was shown too long is taken from the one right after it.
    while (m_dSecondsLeft <= 0.0)
    {
        m_entries.pop_front();
        if (m_entries.empty())
        {
            Clear();
            return;
        }
        m_dSecondsLeft += m_entries.front().dSeconds;
    }
    m_bShown = true;
    m_strShown = m_entries.front().strText;
}

void CTextQueue::Clear()
{
    m_entries.clear();
    m_bShown = false;
    m_strShown.clear();
    m_dSecondsLeft = 0.0;
}

} // namespace amber
