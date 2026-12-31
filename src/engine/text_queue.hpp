/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    text_queue.hpp
 * Purpose: Texts that are shown one after the other, each for its time.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <deque>
#include <string>

namespace amber
{

class CTextQueue
{
public:
    struct SEntry
    {
        // In UTF-8; an empty one is a pause.
        std::string strText;
        double dSeconds = 0.0;
        // For Remove.
        std::uint64_t uOwner = 0;
    };

    // The text waits until all before it have had their time, at least until the
    // next Update.
    void Add(SEntry entry);

    // Removes the texts of this owner, also the one shown.
    void Remove(std::uint64_t uOwner);

    // To be called once per frame.
    void Update(double dSeconds);

    // In UTF-8, empty for none.
    const std::string& GetText() const
    {
        return m_strShown;
    }

    void Clear();

private:
    // The first one is shown if m_bShown.
    std::deque<SEntry> m_entries;
    bool m_bShown = false;
    std::string m_strShown;
    // For the text shown.
    double m_dSecondsLeft = 0.0;
};

} // namespace amber
