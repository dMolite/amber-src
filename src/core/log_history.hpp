/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_history.hpp
 * Purpose: Keeps the latest log messages for display, for example in the log
 *          panel of the explorer. Messages may arrive on any thread; they are
 *          read on one thread after Update.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/log.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>

namespace amber
{

struct SLogMessage
{
    // Time since InitLogging.
    std::int64_t iMilliseconds = 0;
    ELogLevel eLevel = ELogLevel::LEVEL_INFO;
    std::string strText;
};

class CLogHistory
{
public:
    // Holds at most uCapacity messages; the oldest go first.
    explicit CLogHistory(std::size_t uCapacity);

    // Any thread.
    void Add(SLogMessage message);

    // On the reading thread: takes over the messages added since the last
    // call and returns how many there were. They are the last ones of Get.
    std::size_t Update();

    // On the reading thread, valid until the next Update or Clear.
    const std::deque<SLogMessage>& Get() const
    {
        return m_messages;
    }

    // On the reading thread: forgets all messages, also those not yet taken.
    void Clear();

private:
    std::size_t m_uCapacity;
    std::deque<SLogMessage> m_messages;

    std::mutex m_pendingMutex;
    std::deque<SLogMessage> m_pending;
};

} // namespace amber
