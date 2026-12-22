/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    debug_overlay.cpp
 * Purpose: Windows of Dear ImGui over the picture of the viewers.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/debug_overlay.hpp"

#include "core/log.hpp"
#include "formats/text.hpp"
#include "render/render_context.hpp"
#include "render/view_settings.hpp"
#include "toolkit/level_triggers.hpp"
#include "ui/bounds_choice.hpp"
#include "ui/hardware_view.hpp"
#include "ui/theme.hpp"
#include "ui/view_marker.hpp"
#include "viewer/model_viewer.hpp"
#include "viewer/world_viewer.hpp"

#include <imgui.h>

#include <format>
#include <utility>

namespace amber
{

namespace
{

// Width of the Selected window in lines of text.
constexpr float SELECTION_WIDTH = 28.0F;
// Where the Placements window starts, in parts of the height of the window,
// and how wide it is in lines of text.
constexpr float PLACEMENTS_TOP = 0.3F;
constexpr float PLACEMENTS_HEIGHT = 0.6F;
constexpr float PLACEMENTS_WIDTH = 24.0F;

// A ring around the selection, or an arrow to it while it is out of view, and
// the lines between triggers and what they name.
void DrawSelectionMarker(const CWorldViewer& world)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0F || io.DisplaySize.y <= 0.0F)
    {
        return;
    }
    const float flAspect = io.DisplaySize.x / io.DisplaySize.y;
    for (const SViewLine& line : world.GetTriggerLines(flAspect))
    {
        ui::DrawViewLink(*ImGui::GetBackgroundDrawList(), ImVec2(0.0F, 0.0F), io.DisplaySize, {line.flX0, line.flY0},
                         {line.flX1, line.flY1}, ui::palette::TRIGGER);
    }
    const std::optional<SViewCircle> circle = world.GetSelectionCircle(flAspect);
    if (!circle)
    {
        return;
    }
    const std::string strDistance = std::format("{:.0f} m", circle->flDistance);
    ui::DrawViewMarker(
        *ImGui::GetBackgroundDrawList(), ImVec2(0.0F, 0.0F), io.DisplaySize,
        {circle->flX, circle->flY, circle->flRadius, circle->flDistance, circle->bInFront, strDistance.c_str()});
}

} // namespace

std::array<STimeRow, 5> GetTimeRows(const SFrameReport& report)
{
    return {{
        {"Frame", "From the start of one frame to the next, waiting for V-Sync included", report.frame},
        {"Update", "Events and steps of the game: our own work, without OpenGL", report.update},
        {"Render", "Drawing up to Present; may hold waiting for the driver when its queue is full", report.render},
        {"GPU world", "The graphics card drawing the level or model and copying it into the window", report.worldGpu},
        {"GPU overlay", "The graphics card drawing this overlay and the console", report.overlayGpu},
    }};
}

std::string DescribeDrawCounts(const SDrawCounts& counts)
{
    return std::format("{} draw calls, {} meshes in {} copies, {} triangles", counts.uDrawCalls, counts.uMeshes,
                       counts.uCopies, counts.uTriangles);
}

CDebugOverlay::CDebugOverlay(CRenderContext& renderContext, SViewSettings& viewSettings, const SFrameReport& report,
                             std::string strVersion)
    : m_renderContext(renderContext), m_viewSettings(viewSettings), m_report(report),
      m_strVersion(std::move(strVersion))
{
}

void CDebugOverlay::Reset()
{
    m_shownSelection.reset();
    m_bFoundValid = false;
}

void CDebugOverlay::Draw(CWorldViewer* pWorld, const CModelViewer* pViewer)
{
    DrawProgram(pWorld, pViewer);
    if (pWorld != nullptr)
    {
        DrawSelectionMarker(*pWorld);
        DrawPlacements(*pWorld);
    }
    DrawSelection(pWorld);
}

void CDebugOverlay::DrawProgram(const CWorldViewer* pWorld, const CModelViewer* pViewer)
{
    const float flMargin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(flMargin, flMargin), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Amber Render", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextColored(ui::palette::TEXT_MUTED, "Version %s", m_strVersion.c_str());
        DrawFrameTimes();
        if (pWorld != nullptr)
        {
            ImGui::TextUnformatted(pWorld->GetTitle().c_str());
        }
        else if (pViewer != nullptr)
        {
            ImGui::TextUnformatted(pViewer->GetTitle().c_str());
        }
        ImGui::Separator();
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Escape clears the selection, F1 or Escape closes the overlay");
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Drag in the scene to turn, W A S D to move");
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "F2 opens the console");
        if (pWorld != nullptr)
        {
            ImGui::TextColored(ui::palette::TEXT_DISABLED, "Click or I selects, Placements searches");
            ImGui::TextColored(ui::palette::TEXT_DISABLED, "H shows hidden objects, K triggers, X bounds");
            ImGui::Separator();
            ui::DrawBoundsChoice(m_viewSettings.eBoxView);
        }
        if (ImGui::CollapsingHeader("Hardware"))
        {
            ui::DrawHardware(ui::DescribeHardware(m_renderContext));
        }
    }
    ImGui::End();
}

void CDebugOverlay::DrawFrameTimes()
{
    ImGui::TextColored(ui::palette::AMBER, "%.0f frames/s", m_report.dFramesPerSecond);
    ImGui::SameLine();
    bool bVSync = m_renderContext.IsVSync();
    if (ImGui::Checkbox("V-Sync", &bVSync))
    {
        m_renderContext.SetVSync(bVSync);
        LogInfo("V-Sync {}", m_renderContext.IsVSync() ? "on" : "off");
    }
    ImGui::SetItemTooltip("Waits for the screen; off, the frames show what the computer can do");
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("frame_times", 4, TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupColumn("ms");
    ImGui::TableSetupColumn("Average");
    ImGui::TableSetupColumn("99 %");
    ImGui::TableSetupColumn("Max");
    ImGui::TableHeadersRow();
    for (const STimeRow& row : GetTimeRows(m_report))
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.szName);
        ImGui::SetItemTooltip("%s", row.szTooltip);
        for (const double dValue : {row.times.dAverage, row.times.dHigh, row.times.dMax})
        {
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", dValue);
        }
    }
    ImGui::EndTable();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", DescribeDrawCounts(m_report.drawCounts).c_str());
}

void CDebugOverlay::DrawPlacements(CWorldViewer& world)
{
    const std::vector<SPlacementRow>& vecRows = world.GetPlacementRows();
    if (vecRows.empty())
    {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float flMargin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(flMargin, io.DisplaySize.y * PLACEMENTS_TOP), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(flMargin * PLACEMENTS_WIDTH, io.DisplaySize.y * PLACEMENTS_HEIGHT),
                             ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Placements"))
    {
        ImGui::End();
        return;
    }
    ImGui::Checkbox("Triggers", &m_bTriggersOnly);
    ImGui::SetItemTooltip("Only triggers; K shows their volumes");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0F);
    ImGui::InputTextWithHint("##search", "Search name or class", m_szSearch.data(), m_szSearch.size());
    // Searched again only when the text or the setting changes.
    const std::string strSearch = formats::ToLower(m_szSearch.data());
    if (!m_bFoundValid || strSearch != m_strFoundFor || m_bTriggersOnly != m_bFoundTriggersOnly)
    {
        m_vecFound.clear();
        for (std::size_t i = 0; i < vecRows.size(); ++i)
        {
            const bool bKind = !m_bTriggersOnly || toolkit::IsTriggerClass(vecRows[i].strClass);
            if (bKind && vecRows[i].strSearch.find(strSearch) != std::string::npos)
            {
                m_vecFound.push_back(i);
            }
        }
        m_strFoundFor = strSearch;
        m_bFoundTriggersOnly = m_bTriggersOnly;
        m_bFoundValid = true;
    }
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu of %zu placements", m_vecFound.size(), vecRows.size());
    constexpr ImGuiTableFlags TABLE_FLAGS =
        ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_NoSavedSettings;
    if (ImGui::BeginTable("placements", 2, TABLE_FLAGS))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Class", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        const std::optional<std::size_t> selected = world.GetSelectedPlacement();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(m_vecFound.size()));
        while (clipper.Step())
        {
            for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
            {
                const std::size_t uPlacement = m_vecFound[static_cast<std::size_t>(iRow)];
                const SPlacementRow& row = vecRows[uPlacement];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID(iRow);
                if (ImGui::Selectable(row.strName.c_str(), selected == uPlacement, ImGuiSelectableFlags_SpanAllColumns))
                {
                    world.SelectPlacement(uPlacement);
                    world.FlyToSelection();
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", row.strClass.c_str());
            }
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

void CDebugOverlay::DrawSelection(CWorldViewer* pWorld)
{
    if (pWorld == nullptr || !pWorld->GetSelectedPlacement())
    {
        m_shownSelection.reset();
        return;
    }
    if (m_shownSelection != pWorld->GetSelectedPlacement())
    {
        m_shownSelection = pWorld->GetSelectedPlacement();
        m_detailsView.Reset();
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float flMargin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - flMargin, flMargin), ImGuiCond_FirstUseEver, ImVec2(1.0F, 0.0F));
    ImGui::SetNextWindowSize(ImVec2(flMargin * SELECTION_WIDTH, io.DisplaySize.y * 0.6F), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Selected"))
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::AMBER);
        ImGui::TextWrapped("%s", pWorld->GetSelectedLine().c_str());
        ImGui::PopStyleColor();
        if (ImGui::SmallButton("Fly There"))
        {
            pWorld->FlyToSelection();
        }
        if (const toolkit::SEntryDetails* pDetails = pWorld->GetSelectedDetails(); pDetails != nullptr)
        {
            // Of the links the engine follows only those to placements: it
            // selects the placement and flies there.
            const ui::SDetailsLink link = m_detailsView.Draw(*pDetails, std::nullopt, ui::ELinks::PLACEMENTS);
            if (link.placement)
            {
                pWorld->SelectPlacement(*link.placement);
                pWorld->FlyToSelection();
            }
        }
    }
    ImGui::End();
}

} // namespace amber
