/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    progress.hpp
 * Purpose: How far a long task has come, written by the thread that does it
 *          and read by another one, with a request to stop.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

namespace amber::formats
{

// The reason a function gives when it stopped because the task was canceled.
constexpr std::string_view CANCELED = "canceled";

// What the amounts of a part count.
enum class EProgressUnit
{
    ITEMS,
    BYTES,
};

// A copy of the progress at one moment.
struct SProgressState
{
    // The step of the task, counted from 1; 0 before the first one.
    std::size_t uStep = 0;
    std::size_t uStepCount = 0;
    std::string strStep;
    // A part of the step, set by the functions that do the work. Empty if the
    // step has none yet.
    std::string strPart;
    std::uint64_t uDone = 0;
    // 0 if the size of the part is not known.
    std::uint64_t uTotal = 0;
    EProgressUnit eUnit = EProgressUnit::ITEMS;
    // The whole task from 0 to 1. Every step counts the same; it never goes
    // back when a step begins a new part.
    float flFraction = 0.0F;
};

// A task is divided into steps that its caller names. The functions that do
// the work divide a step into parts with an amount each. All members may be
// called from any thread.
class CProgress
{
public:
    // Starts a task of uStepCount steps and forgets an earlier cancel.
    void Start(std::size_t uStepCount);

    // Starts the next step.
    void BeginStep(std::string strText);

    // Starts a part of the current step; uTotal is 0 if its size is not known.
    void BeginPart(std::string strText, std::uint64_t uTotal, EProgressUnit eUnit = EProgressUnit::ITEMS);

    // The size of the current part, for functions that learn it only once they
    // have begun.
    void SetTotal(std::uint64_t uTotal);

    // How much of the current part is done. Cheap enough for inner loops.
    void SetDone(std::uint64_t uDone)
    {
        m_uDone.store(uDone, std::memory_order_relaxed);
    }

    // Asks the task to stop. The functions that do the work look at it now
    // and then and return with the reason CANCELED.
    void Cancel()
    {
        m_bCanceled.store(true, std::memory_order_relaxed);
    }

    bool IsCanceled() const
    {
        return m_bCanceled.load(std::memory_order_relaxed);
    }

    SProgressState GetState() const;

private:
    mutable std::mutex m_mutex;
    std::size_t m_uStep = 0;
    std::size_t m_uStepCount = 0;
    std::string m_strStep;
    std::string m_strPart;
    std::uint64_t m_uTotal = 0;
    EProgressUnit m_eUnit = EProgressUnit::ITEMS;
    // The highest fraction given out so far.
    mutable float m_flShown = 0.0F;
    std::atomic<std::uint64_t> m_uDone = 0;
    std::atomic<bool> m_bCanceled = false;
};

// Helpers for functions whose progress is optional: they do nothing for
// nullptr.
inline void BeginPart(CProgress* pProgress, std::string strText, std::uint64_t uTotal,
                      EProgressUnit eUnit = EProgressUnit::ITEMS)
{
    if (pProgress != nullptr)
    {
        pProgress->BeginPart(std::move(strText), uTotal, eUnit);
    }
}

inline void SetDone(CProgress* pProgress, std::uint64_t uDone)
{
    if (pProgress != nullptr)
    {
        pProgress->SetDone(uDone);
    }
}

inline void SetTotal(CProgress* pProgress, std::uint64_t uTotal)
{
    if (pProgress != nullptr)
    {
        pProgress->SetTotal(uTotal);
    }
}

inline bool IsCanceled(const CProgress* pProgress)
{
    return pProgress != nullptr && pProgress->IsCanceled();
}

} // namespace amber::formats
