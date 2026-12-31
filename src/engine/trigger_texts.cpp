/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_texts.cpp
 * Purpose: The queue of the texts, see trigger_texts.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/trigger_texts.hpp"

#include <algorithm>
#include <utility>

namespace amber
{

void CTriggerTexts::Fire(const toolkit::SLevelStructure& structure, const toolkit::SLevelTriggers& triggers,
                         std::size_t uPlacement, std::uint32_t uFiredBefore)
{
    const auto it = triggers.byPlacement.find(uPlacement);
    if (it == triggers.byPlacement.end())
    {
        return;
    }
    for (toolkit::STextAction& action :
         toolkit::FindTextActions(structure.table, triggers.vecTriggers[it->second], uFiredBefore))
    {
        m_vecLater.push_back({.strText = std::move(action.strText), .dWait = action.flDelay});
    }
}

void CTriggerTexts::Update(double dSeconds)
{
    for (SLaterText& later : m_vecLater)
    {
        later.dWait -= dSeconds;
    }
    // Those of one trigger are in their order already.
    std::ranges::stable_sort(m_vecLater, {}, &SLaterText::dWait);
    while (!m_vecLater.empty() && m_vecLater.front().dWait <= 0.0)
    {
        m_queue.Add({.strText = std::move(m_vecLater.front().strText), .dSeconds = toolkit::TEXT_SECONDS});
        m_vecLater.erase(m_vecLater.begin());
    }
    m_queue.Update(dSeconds);
}

void CTriggerTexts::Clear()
{
    m_vecLater.clear();
    m_queue.Clear();
}

} // namespace amber
