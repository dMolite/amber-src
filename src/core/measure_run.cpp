/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    measure_run.cpp
 * Purpose: Order of the measuring run and its Markdown table.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/measure_run.hpp"

#include <algorithm>
#include <format>
#include <numbers>
#include <utility>

namespace amber
{

namespace
{

constexpr double MILLISECONDS_PER_SECOND = 1000.0;

// "F:/data/be.grf" gives "be"; both kinds of slash count.
std::string LevelName(const std::string& strPath)
{
    const std::size_t uSlash = strPath.find_last_of("/\\");
    std::string strName = uSlash == std::string::npos ? strPath : strPath.substr(uSlash + 1);
    const std::size_t uDot = strName.find_last_of('.');
    if (uDot != std::string::npos && uDot > 0)
    {
        strName.resize(uDot);
    }
    return strName;
}

} // namespace

std::string FormatMeasureTable(const std::vector<SMeasureRow>& vecRows)
{
    std::string strTable =
        "| Level | V-Sync | Frames/s | Frame ms | Update ms | Render ms | GPU ms | Draw calls | Triangles |\n"
        "|---|---|--:|--:|--:|--:|--:|--:|--:|\n";
    for (const SMeasureRow& row : vecRows)
    {
        strTable +=
            std::format("| {} | {} | {:.0f} | {} | {} | {} | {} | {} | {} |\n", row.strLevel, row.bVSync ? "on" : "off",
                        row.dFramesPerSecond, FormatTimes(row.frame), FormatTimes(row.update), FormatTimes(row.render),
                        FormatTimes(row.gpu), row.uDrawCalls, row.uTriangles);
    }
    return strTable;
}

CMeasureRun::CMeasureRun(std::vector<std::string> vecLevels)
    : m_vecLevels(std::move(vecLevels)), m_ePhase(m_vecLevels.empty() ? EPhase::DONE : EPhase::LOAD)
{
}

std::optional<std::string> CMeasureRun::TakeLevelToLoad()
{
    if (m_ePhase != EPhase::LOAD)
    {
        return std::nullopt;
    }
    m_ePhase = EPhase::SETTLE;
    m_dPhaseSeconds = 0.0;
    m_bVSync = true;
    return m_vecLevels[m_uLevel];
}

void CMeasureRun::SkipLevel()
{
    if (m_ePhase != EPhase::DONE)
    {
        NextLevel();
    }
}

void CMeasureRun::AddFrame(double dFrameSeconds, const SWorkTimes& work, std::size_t uDrawCalls, std::size_t uTriangles)
{
    if (m_ePhase == EPhase::SETTLE)
    {
        m_dPhaseSeconds += dFrameSeconds;
        if (m_dPhaseSeconds >= SETTLE_SECONDS)
        {
            // The frame that ends the wait is not measured yet.
            m_ePhase = EPhase::TURN;
            m_dPhaseSeconds = 0.0;
            m_frameTimes.Clear();
            m_updateTimes.Clear();
            m_renderTimes.Clear();
            m_gpuTimes.Clear();
            m_uDrawCalls = 0;
            m_uTriangles = 0;
        }
        return;
    }
    if (m_ePhase != EPhase::TURN)
    {
        return;
    }
    m_frameTimes.Add(dFrameSeconds * MILLISECONDS_PER_SECOND);
    m_updateTimes.Add(work.dUpdateMilliseconds);
    m_renderTimes.Add(work.dRenderMilliseconds);
    m_uDrawCalls = std::max(m_uDrawCalls, uDrawCalls);
    m_uTriangles = std::max(m_uTriangles, uTriangles);
    m_dPhaseSeconds += dFrameSeconds;
    if (m_dPhaseSeconds >= TURN_SECONDS)
    {
        FinishTurn();
    }
}

void CMeasureRun::AddGpuTime(double dMilliseconds)
{
    if (m_ePhase == EPhase::TURN)
    {
        m_gpuTimes.Add(dMilliseconds);
    }
}

float CMeasureRun::GetTurnAngle() const
{
    if (m_ePhase != EPhase::TURN)
    {
        return 0.0F;
    }
    return static_cast<float>(2.0 * std::numbers::pi * std::min(m_dPhaseSeconds / TURN_SECONDS, 1.0));
}

std::string CMeasureRun::Describe() const
{
    if (m_ePhase == EPhase::DONE)
    {
        return "done";
    }
    return std::format("{} ({}/{}), V-Sync {}", LevelName(m_vecLevels[m_uLevel]), m_uLevel + 1, m_vecLevels.size(),
                       m_bVSync ? "on" : "off");
}

void CMeasureRun::FinishTurn()
{
    SMeasureRow row;
    row.strLevel = LevelName(m_vecLevels[m_uLevel]);
    row.bVSync = m_bVSync;
    row.frame = m_frameTimes.Summarize();
    row.update = m_updateTimes.Summarize();
    row.render = m_renderTimes.Summarize();
    row.gpu = m_gpuTimes.Summarize();
    row.dFramesPerSecond = static_cast<double>(row.frame.uCount) / m_dPhaseSeconds;
    row.uDrawCalls = m_uDrawCalls;
    row.uTriangles = m_uTriangles;
    m_vecRows.push_back(std::move(row));

    if (m_bVSync)
    {
        m_bVSync = false;
        m_ePhase = EPhase::SETTLE;
        m_dPhaseSeconds = 0.0;
    }
    else
    {
        NextLevel();
    }
}

void CMeasureRun::NextLevel()
{
    ++m_uLevel;
    m_ePhase = m_uLevel < m_vecLevels.size() ? EPhase::LOAD : EPhase::DONE;
}

} // namespace amber
