/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    status_bar.cpp
 * Purpose: The status bar of the explorer, see status_bar.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "status_bar.hpp"

#include "toolkit/files.hpp"
#include "ui/theme.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <format>
#include <tuple>

namespace amber::explorer
{

void DrawStatusBar(const SStatus& status)
{
    constexpr ImGuiWindowFlags FLAGS =
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar;
    // As high as the menu bar, which it matches in look.
    if (ImGui::BeginViewportSideBar("##StatusBar", ImGui::GetMainViewport(), ImGuiDir_Down, ImGui::GetFrameHeight(),
                                    FLAGS) &&
        ImGui::BeginMenuBar())
    {
        // The version keeps the same distance from the right edge. Measured on
        // the screen: within the menu bar SameLine counts from another start.
        const float flLeft = ImGui::GetWindowPos().x;
        const float flMargin = ImGui::GetCursorScreenPos().x - flLeft;
        if (status.strPath.empty() && status.strAudioPath.empty())
        {
            ImGui::TextColored(ui::palette::TEXT_DISABLED, "No file open");
        }
        bool bFirst = true;
        for (const auto& [pPath, uCount, szUnit] : {std::tuple{&status.strPath, status.uEntries, "entries"},
                                                    std::tuple{&status.strAudioPath, status.uSounds, "sounds"}})
        {
            if (pPath->empty())
            {
                continue;
            }
            if (!bFirst)
            {
                ImGui::SameLine();
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "|");
                ImGui::SameLine();
            }
            bFirst = false;
            const std::string strName = toolkit::PathToUtf8(toolkit::PathFromUtf8(*pPath).filename());
            ImGui::TextColored(ui::palette::AMBER, "%s", strName.c_str());
            ImGui::SetItemTooltip("%s", pPath->c_str());
            ImGui::SameLine();
            ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu %s", uCount, szUnit);
        }

        const std::string strVersion = std::format("Amber Explorer {}", AMBER_VERSION);
        const float flWidth = ImGui::CalcTextSize(strVersion.c_str()).x;
        const float flRight = flLeft + ImGui::GetWindowWidth() - flMargin - flWidth;
        ImGui::SameLine();
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(std::max(flRight, cursor.x), cursor.y));
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "%s", strVersion.c_str());
        ImGui::EndMenuBar();
    }
    ImGui::End();
}

} // namespace amber::explorer
