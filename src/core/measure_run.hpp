/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    measure_run.hpp
 * Purpose: The order of a measuring run over many levels and the table of
 *          its results. Pure arithmetic without a clock; the engine loads
 *          the levels, switches V-Sync and turns the camera as told.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/frame_statistics.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

// What the processor did for one frame, in milliseconds. Update is the events
// and steps, our own work without OpenGL. Render is the drawing up to Present;
// it may hold waiting for the driver, since the driver blocks whichever call
// finds its queue full.
struct SWorkTimes
{
    double dUpdateMilliseconds = 0.0;
    double dRenderMilliseconds = 0.0;
};

// The result of one turn in one level.
struct SMeasureRow
{
    // The name of the level file without folder and extension.
    std::string strLevel;
    bool bVSync = false;
    double dFramesPerSecond = 0.0;
    SFrameTimes frame;
    SFrameTimes update;
    SFrameTimes render;
    SFrameTimes gpu;
    // The most any frame of the turn drew.
    std::size_t uDrawCalls = 0;
    std::size_t uTriangles = 0;
};

// A Markdown table with one line for each row; times in milliseconds as
// average / 99 % / maximum.
std::string FormatMeasureTable(const std::vector<SMeasureRow>& vecRows);

// Measures each level twice, first with V-Sync, then without. After loading,
// and again after switching V-Sync, it waits SETTLE_SECONDS; then the camera
// turns once around in TURN_SECONDS while the times are collected.
class CMeasureRun
{
public:
    static constexpr double SETTLE_SECONDS = 2.0;
    static constexpr double TURN_SECONDS = 10.0;

    // vecLevels holds the paths of the level files, in the order to measure.
    explicit CMeasureRun(std::vector<std::string> vecLevels);

    // The path of the level to load now, once; then nothing until the next
    // level is due.
    std::optional<std::string> TakeLevelToLoad();

    // The level just taken could not be loaded; the run goes on with the next.
    void SkipLevel();

    // Adds one drawn frame with what it drew and moves on by its length.
    void AddFrame(double dFrameSeconds, const SWorkTimes& work, std::size_t uDrawCalls, std::size_t uTriangles);

    // Adds a time of the graphics card for the world, in milliseconds.
    void AddGpuTime(double dMilliseconds);

    bool WantsVSync() const
    {
        return m_bVSync;
    }

    // How far the camera has turned from where it looked first, in radians.
    float GetTurnAngle() const;

    // True once every level was measured or skipped.
    bool IsDone() const
    {
        return m_ePhase == EPhase::DONE;
    }

    // Where the run is, such as "be (1/10), V-Sync on".
    std::string Describe() const;

    // One row for each finished turn.
    const std::vector<SMeasureRow>& GetRows() const
    {
        return m_vecRows;
    }

private:
    enum class EPhase
    {
        // The level waits to be taken by TakeLevelToLoad.
        LOAD,
        SETTLE,
        TURN,
        DONE,
    };

    void FinishTurn();
    void NextLevel();

    std::vector<std::string> m_vecLevels;
    std::size_t m_uLevel = 0;
    EPhase m_ePhase = EPhase::LOAD;
    bool m_bVSync = true;
    double m_dPhaseSeconds = 0.0;
    CFrameStatistics m_frameTimes;
    CFrameStatistics m_updateTimes;
    CFrameStatistics m_renderTimes;
    CFrameStatistics m_gpuTimes;
    std::size_t m_uDrawCalls = 0;
    std::size_t m_uTriangles = 0;
    std::vector<SMeasureRow> m_vecRows;
};

} // namespace amber
