/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    loader.hpp
 * Purpose: Runs a loading task of the explorer on its own thread and shows its
 *          progress in a modal dialog, which also offers to cancel it, or
 *          in the background for the status bar.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/stopwatch.hpp"
#include "formats/progress.hpp"

#include <atomic>
#include <cstddef>
#include <functional>
#include <string>
#include <thread>

namespace amber::explorer
{

// One task at a time. Its work runs on the thread and must only read what the
// explorer does not change meanwhile; the dialog keeps the user from opening
// or closing files until the task is finished. A loader in the background
// shows no dialog, so the explorer stops it before it changes what the task
// reads. The result is handed over on the main thread.
class CLoader
{
public:
    // Runs on the thread; reports through progress and returns early if it is
    // canceled. It must not throw.
    using Work = std::function<void(formats::CProgress& progress)>;
    // Runs on the main thread once the work has returned. bCanceled is set if
    // the user canceled the task.
    using Finish = std::function<void(bool bCanceled)>;
    // Runs on the main thread once per frame after the work, for what needs
    // that thread, like OpenGL, while the dialog stays. Returns true when it is
    // done; it should take only a part of a frame each time.
    using MainStep = std::function<bool(formats::CProgress& progress)>;

    // bDialog chooses the modal dialog; without it the task runs in the
    // background and the status bar shows it.
    explicit CLoader(bool bDialog = true) : m_bDialog(bDialog)
    {
    }
    // Cancels a running task and waits for it.
    ~CLoader();

    CLoader(const CLoader&) = delete;
    CLoader& operator=(const CLoader&) = delete;
    CLoader(CLoader&&) = delete;
    CLoader& operator=(CLoader&&) = delete;

    bool IsBusy() const
    {
        return m_bBusy;
    }

    // strTitle names what is loaded, uStepCount is the number of steps the
    // work and mainStep begin. mainStep may be empty. Returns false and does
    // nothing while another task runs.
    bool Start(std::string strTitle, std::size_t uStepCount, Work work, Finish finish, MainStep mainStep = nullptr);

    // Call once per frame between ImGui::NewFrame and ImGui::Render, outside
    // of any window: draws the dialog while a task runs, and calls its Finish
    // once the work has returned.
    void Update();

    // Cancels a running task and waits for it without calling its Finish.
    void Stop();

    // Asks the running task to stop; its Finish follows with bCanceled set.
    void Cancel();

    // Cancels a running task, waits for it and calls its Finish with
    // bCanceled set, on the calling main thread.
    void Abort();

    const std::string& GetTitle() const
    {
        return m_strTitle;
    }

    formats::SProgressState GetState() const
    {
        return m_progress.GetState();
    }

    bool IsCanceled() const
    {
        return m_progress.IsCanceled();
    }

private:
    void DrawDialog();

    bool m_bDialog = true;
    std::string m_strTitle;
    formats::CProgress m_progress;
    std::thread m_thread;
    // From Start until Finish is called.
    bool m_bBusy = false;
    // Set by the thread when the work has returned.
    std::atomic<bool> m_bDone = false;
    Finish m_finish;
    MainStep m_mainStep;
    CStopwatch m_time;
};

} // namespace amber::explorer
