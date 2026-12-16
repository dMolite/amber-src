/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    status_bar.cpp
 * Purpose: The status bar of the explorer, see status_bar.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "status_bar.hpp"

#include "core/version.hpp"
#include "loader.hpp"

#include "toolkit/files.hpp"
#include "ui/theme.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <format>
#include <tuple>

namespace amber::explorer
{

namespace
{

// Width of the progress bar in heights of the font.
constexpr float PROGRESS_WIDTH = 8.0F;

// The task in the background: what it does, how far it is and a cross that
// cancels it. Returns true when the cross is clicked.
bool DrawBackgroundTask(const CLoader& loader)
{
    const formats::SProgressState state = loader.GetState();
    const bool bCanceling = loader.IsCanceled();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%s %s", bCanceling ? "Canceling" : "Loading",
                       loader.GetTitle().c_str());
    if (!state.strStep.empty())
    {
        ImGui::SetItemTooltip("Step %zu of %zu: %s", state.uStep, state.uStepCount, state.strStep.c_str());
    }
    ImGui::SameLine();
    const std::string strPercent = std::format("{:.0f} %", state.flFraction * 100.0F);
    const float flHeight = ImGui::GetTextLineHeight();
    ImGui::ProgressBar(state.flFraction, ImVec2(ImGui::GetFontSize() * PROGRESS_WIDTH, flHeight), strPercent.c_str());
    if (bCanceling)
    {
        return false;
    }
    ImGui::SameLine();
    const ImVec2 cursor = ImGui::GetCursorScreenPos();
    const bool bClicked = ImGui::CloseButton(ImGui::GetID("##cancel_background"), cursor);
    ImGui::SetItemTooltip("Cancel loading");
    // The cross is drawn as its own item; the line goes on after it.
    ImGui::SetCursorScreenPos(ImVec2(cursor.x + flHeight, cursor.y));
    ImGui::Dummy(ImVec2(0.0F, 0.0F));
    return bClicked;
}

} // namespace

bool DrawStatusBar(const SStatus& status)
{
    bool bCancel = false;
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
        if (status.pBackground != nullptr && status.pBackground->IsBusy())
        {
            ImGui::SameLine();
            ImGui::TextColored(ui::palette::TEXT_DISABLED, "|");
            ImGui::SameLine();
            bCancel = DrawBackgroundTask(*status.pBackground);
        }

        const std::string strVersion = std::format("Amber Explorer {}", GetVersionText());
        const float flWidth = ImGui::CalcTextSize(strVersion.c_str()).x;
        const float flRight = flLeft + ImGui::GetWindowWidth() - flMargin - flWidth;
        ImGui::SameLine();
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(std::max(flRight, cursor.x), cursor.y));
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "%s", strVersion.c_str());
        ImGui::EndMenuBar();
    }
    ImGui::End();
    return bCancel;
}

} // namespace amber::explorer
