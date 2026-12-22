/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    debug_overlay.hpp
 * Purpose: The windows of the debug overlay: times of the frames, hardware,
 *          the placements of the level and the one selected.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/frame_statistics.hpp"
#include "render/scene_renderer.hpp"
#include "ui/details_view.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

class CModelViewer;
class CRenderContext;
class CWorldViewer;
struct SViewSettings;

// What the engine measured, in the times of the last whole second.
struct SFrameReport
{
    double dFramesPerSecond = 0.0;
    SFrameTimes frame;
    SFrameTimes update;
    SFrameTimes render;
    SFrameTimes worldGpu;
    SFrameTimes overlayGpu;
    // What the viewers drew in the last frame.
    SDrawCounts drawCounts;
};

struct STimeRow
{
    const char* szName;
    const char* szTooltip;
    SFrameTimes times;
};

// The times of the report with their names, for a table.
std::array<STimeRow, 5> GetTimeRows(const SFrameReport& report);

std::string DescribeDrawCounts(const SDrawCounts& counts);

// Draws into the frame of Dear ImGui that has begun. Whether the overlay is
// open and who gets the mouse is up to the engine.
class CDebugOverlay
{
public:
    // The first three must outlive the overlay; it switches V-Sync and changes
    // the settings of the view.
    CDebugOverlay(CRenderContext& renderContext, SViewSettings& viewSettings, const SFrameReport& report,
                  std::string strVersion);

    // Forgets what it knows of the level; call it before another one opens.
    void Reset();

    // With the level or the model shown, nullptr for none. Choosing a placement
    // selects it in the level and flies there.
    void Draw(CWorldViewer* pWorld, const CModelViewer* pViewer);

private:
    static constexpr std::size_t SEARCH_SIZE = 128;

    // The window with the version, the times, the keys and the hardware.
    void DrawProgram(const CWorldViewer* pWorld, const CModelViewer* pViewer);
    // The frame rate, the times of the frames and what the last one drew, with
    // the switch for V-Sync.
    void DrawFrameTimes();
    // The window that searches the placements by name or class.
    void DrawPlacements(CWorldViewer& world);
    // The window with the placement selected in the level.
    void DrawSelection(CWorldViewer* pWorld);

    CRenderContext& m_renderContext;
    SViewSettings& m_viewSettings;
    const SFrameReport& m_report;
    std::string m_strVersion;
    ui::CDetailsView m_detailsView;
    std::optional<std::size_t> m_shownSelection;
    // The search text of the Placements window and the rows it finds,
    // positions in CWorldViewer::GetPlacementRows.
    std::array<char, SEARCH_SIZE> m_szSearch{};
    std::string m_strFoundFor;
    // Only triggers are listed; m_bFoundTriggersOnly is the setting of the
    // rows found.
    bool m_bTriggersOnly = false;
    bool m_bFoundTriggersOnly = false;
    std::vector<std::size_t> m_vecFound;
    bool m_bFoundValid = false;
};

} // namespace amber
