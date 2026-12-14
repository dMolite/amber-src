/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    layout.cpp
 * Purpose: Dock space and default arrangement of the panels, see layout.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "layout.hpp"

#include "core/log.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>

namespace amber::explorer
{

namespace
{

constexpr const char* DOCK_SPACE_NAME = "AmberDockSpace";

// Shares of the window the side panels take at first.
constexpr float LEFT_SHARE = 0.32F;
constexpr float RIGHT_SHARE = 0.24F;
// Rows of messages the Log panel shows at first, and the most of the window
// it may take for them.
constexpr int LOG_LINES = 6;
constexpr float MAX_BOTTOM_SHARE = 0.5F;

// Height of the Log panel for LOG_LINES messages: its tab, the row of buttons,
// the head of the table and the rows below.
float LogPanelHeight()
{
    const ImGuiStyle& style = ImGui::GetStyle();
    const float flRow = ImGui::GetTextLineHeight() + (style.CellPadding.y * 2.0F);
    const float flToolbar = ImGui::GetTextLineHeight() + style.ItemSpacing.y;
    return ImGui::GetFrameHeight() + (style.WindowPadding.y * 2.0F) + flToolbar +
           (flRow * static_cast<float>(LOG_LINES + 1));
}

// The entries and the properties run the full height, the log lies below the
// views in the middle.
void BuildDefaultLayout(ImGuiID dockSpaceId, const ImGuiViewport& viewport)
{
    ImGui::DockBuilderRemoveNode(dockSpaceId);
    ImGui::DockBuilderAddNode(dockSpaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockSpaceId, viewport.WorkSize);

    ImGuiID center = dockSpaceId;
    const ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, LEFT_SHARE, nullptr, &center);
    // The right share is taken from what the left panel leaves.
    const ImGuiID right =
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, RIGHT_SHARE / (1.0F - LEFT_SHARE), nullptr, &center);
    const float flBottomShare = std::min(LogPanelHeight() / viewport.WorkSize.y, MAX_BOTTOM_SHARE);
    const ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, flBottomShare, nullptr, &center);

    // The first panel docked in an area is its front tab.
    ImGui::DockBuilderDockWindow(panel::ENTRIES, left);
    ImGui::DockBuilderDockWindow(panel::TEXTURES, left);
    ImGui::DockBuilderDockWindow(panel::SOUNDS, left);
    ImGui::DockBuilderDockWindow(panel::START, center);
    ImGui::DockBuilderDockWindow(panel::TEXTURE, center);
    ImGui::DockBuilderDockWindow(panel::MODEL, center);
    ImGui::DockBuilderDockWindow(panel::LEVEL, center);
    ImGui::DockBuilderDockWindow(panel::HEX, center);
    ImGui::DockBuilderDockWindow(panel::PROPERTIES, right);
    ImGui::DockBuilderDockWindow(panel::LOG, bottom);
    ImGui::DockBuilderFinish(dockSpaceId);
}

} // namespace

void DrawDockSpace(bool bReset)
{
    const ImGuiViewport* pViewport = ImGui::GetMainViewport();
    const ImGuiID dockSpaceId = ImHashStr(DOCK_SPACE_NAME);
    if (bReset || ImGui::DockBuilderGetNode(dockSpaceId) == nullptr)
    {
        BuildDefaultLayout(dockSpaceId, *pViewport);
        LogDebug("Built the default panel layout ({})", bReset ? "reset" : "none saved");
    }
    // Each tab has its own close button; the one of the whole area would be a
    // second one beside it.
    ImGui::DockSpaceOverViewport(dockSpaceId, pViewport, ImGuiDockNodeFlags_NoCloseButton);
}

bool ShowDockedTab(const char* szPanel)
{
    ImGuiWindow* pPanel = ImGui::FindWindowByName(szPanel);
    if (pPanel == nullptr || pPanel->DockNode == nullptr || pPanel->DockNode->TabBar == nullptr)
    {
        return false;
    }
    pPanel->DockNode->TabBar->NextSelectedTabId = pPanel->TabId;
    return true;
}

void DockNextBeside(const char* szPanel)
{
    const ImGuiWindow* pPanel = ImGui::FindWindowByName(szPanel);
    if (pPanel != nullptr && pPanel->DockId != 0)
    {
        ImGui::SetNextWindowDockID(pPanel->DockId, ImGuiCond_FirstUseEver);
    }
}

} // namespace amber::explorer
