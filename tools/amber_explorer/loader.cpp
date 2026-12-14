/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    loader.cpp
 * Purpose: The loading tasks of the explorer, see loader.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "loader.hpp"

#include "core/log.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <cstdint>
#include <format>
#include <utility>

namespace amber::explorer
{

namespace
{

constexpr const char* DIALOG = "Loading##loader";
// Width of the dialog in heights of the font.
constexpr float DIALOG_WIDTH = 30.0F;

// The amounts of a part, for example "12.3 / 30.3 MB" or "512 / 1411"; empty
// if nothing is counted.
std::string DescribeAmount(const formats::SProgressState& state)
{
    if (state.uTotal == 0)
    {
        return {};
    }
    if (state.eUnit == formats::EProgressUnit::BYTES)
    {
        constexpr double MEGABYTE = 1024.0 * 1024.0;
        return std::format("{:.1f} / {:.1f} MB", static_cast<double>(state.uDone) / MEGABYTE,
                           static_cast<double>(state.uTotal) / MEGABYTE);
    }
    return std::format("{} / {}", state.uDone, state.uTotal);
}

} // namespace

CLoader::~CLoader()
{
    Stop();
}

bool CLoader::Start(std::string strTitle, std::size_t uStepCount, Work work, Finish finish, MainStep mainStep)
{
    if (IsBusy())
    {
        LogWarning("'{}' is still loading", m_strTitle);
        return false;
    }
    m_strTitle = std::move(strTitle);
    m_finish = std::move(finish);
    m_mainStep = std::move(mainStep);
    m_bBusy = true;
    m_progress.Start(uStepCount);
    m_bDone.store(false);
    m_time = CStopwatch();
    m_thread = std::thread(
        [this, work = std::move(work)]
        {
            work(m_progress);
            m_bDone.store(true);
        });
    return true;
}

void CLoader::Stop()
{
    if (!IsBusy())
    {
        return;
    }
    m_progress.Cancel();
    if (m_thread.joinable())
    {
        m_thread.join();
    }
    m_finish = nullptr;
    m_mainStep = nullptr;
    m_bBusy = false;
}

void CLoader::Cancel()
{
    if (IsBusy() && !m_progress.IsCanceled())
    {
        m_progress.Cancel();
        LogInfo("Canceling '{}'", m_strTitle);
    }
}

void CLoader::Abort()
{
    if (!IsBusy())
    {
        return;
    }
    Cancel();
    if (m_thread.joinable())
    {
        m_thread.join();
    }
    m_mainStep = nullptr;
    m_bBusy = false;
    LogDebug("Loading '{}' aborted after {:.1f} ms", m_strTitle, m_time.GetMilliseconds());
    Finish finish = std::move(m_finish);
    m_finish = nullptr;
    if (finish)
    {
        finish(true);
    }
}

void CLoader::Update()
{
    if (!IsBusy())
    {
        return;
    }
    if (!m_bDone.load())
    {
        DrawDialog();
        return;
    }
    if (m_thread.joinable())
    {
        m_thread.join();
    }
    if (m_mainStep && !m_progress.IsCanceled())
    {
        DrawDialog();
        if (!m_mainStep(m_progress))
        {
            return;
        }
    }
    // The dialog closes in the frame the task ends.
    if (m_bDialog && ImGui::BeginPopupModal(DIALOG, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    m_bBusy = false;
    m_mainStep = nullptr;
    const bool bCanceled = m_progress.IsCanceled();
    LogDebug("Loading '{}' {} after {:.1f} ms", m_strTitle, bCanceled ? "canceled" : "done", m_time.GetMilliseconds());
    Finish finish = std::move(m_finish);
    m_finish = nullptr;
    if (finish)
    {
        finish(bCanceled);
    }
}

void CLoader::DrawDialog()
{
    if (!m_bDialog)
    {
        return;
    }
    if (!ImGui::IsPopupOpen(DIALOG))
    {
        ImGui::OpenPopup(DIALOG);
    }
    const ImGuiViewport* pViewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(pViewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5F, 0.5F));
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * DIALOG_WIDTH, 0.0F));
    if (!ImGui::BeginPopupModal(DIALOG, nullptr,
                                ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                                    ImGuiWindowFlags_NoTitleBar))
    {
        return;
    }
    const formats::SProgressState state = m_progress.GetState();
    ImGui::TextColored(ui::palette::AMBER, "Loading %s", m_strTitle.c_str());
    ImGui::Spacing();
    if (state.uStep != 0)
    {
        ImGui::Text("Step %zu of %zu: %s", state.uStep, state.uStepCount, state.strStep.c_str());
    }
    else
    {
        ImGui::TextUnformatted("Starting");
    }
    // The part may still be empty; the line keeps its place all the same.
    const std::string strAmount = DescribeAmount(state);
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%s%s%s", state.strPart.c_str(), strAmount.empty() ? "" : "  ",
                       strAmount.c_str());
    const std::string strPercent = std::format("{:.0f} %", state.flFraction * 100.0F);
    ImGui::ProgressBar(state.flFraction, ImVec2(-1.0F, 0.0F), strPercent.c_str());
    ImGui::TextColored(ui::palette::TEXT_DISABLED, "%.1f s", m_time.GetMilliseconds() / 1000.0);

    const bool bCanceling = m_progress.IsCanceled();
    ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - ImGui::GetFontSize() * 5.0F);
    ImGui::BeginDisabled(bCanceling);
    if (ImGui::Button(bCanceling ? "Canceling" : "Cancel", ImVec2(ImGui::GetFontSize() * 5.0F, 0.0F)) ||
        (!bCanceling && ImGui::IsKeyPressed(ImGuiKey_Escape)))
    {
        Cancel();
    }
    ImGui::EndDisabled();
    ImGui::EndPopup();
}

} // namespace amber::explorer
