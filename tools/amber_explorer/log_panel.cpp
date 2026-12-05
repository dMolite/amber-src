/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_panel.cpp
 * Purpose: The Log panel of the explorer, see log_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "log_panel.hpp"

#include "theme.hpp"

#include <imgui.h>

#include <cstddef>
#include <format>
#include <string>
#include <vector>

namespace amber::explorer
{

namespace
{

constexpr std::array<ELogLevel, 4> LEVELS = {ELogLevel::LEVEL_DEBUG, ELogLevel::LEVEL_INFO, ELogLevel::LEVEL_WARNING,
                                             ELogLevel::LEVEL_ERROR};

std::size_t LevelIndex(ELogLevel eLevel)
{
    return static_cast<std::size_t>(eLevel);
}

const ImVec4& LevelColour(ELogLevel eLevel)
{
    switch (eLevel)
    {
        case ELogLevel::LEVEL_DEBUG:
            return palette::TEXT_DISABLED;
        case ELogLevel::LEVEL_WARNING:
            return palette::AMBER;
        case ELogLevel::LEVEL_ERROR:
            return palette::RUST_LIGHT;
        case ELogLevel::LEVEL_INFO:
            break;
    }
    return palette::TEXT;
}

// Seconds since the start, like "12.345".
std::string FormatTime(std::int64_t iMilliseconds)
{
    return std::format("{}.{:03}", iMilliseconds / 1000, iMilliseconds % 1000);
}

} // namespace

void CLogPanel::Update()
{
    m_bNewMessages |= m_history.Update();
}

bool CLogPanel::IsShown(ELogLevel eLevel) const
{
    return m_shownLevels[LevelIndex(eLevel)];
}

void CLogPanel::Draw(const char* szName, bool* pOpen)
{
    if (ImGui::Begin(szName, pOpen))
    {
        DrawToolbar();
        DrawMessages();
    }
    ImGui::End();
}

// One slim row: a toggle button per level with its count, then Clear and Copy.
void CLogPanel::DrawToolbar()
{
    std::array<std::size_t, LEVELS.size()> counts = {};
    for (const SLogMessage& message : m_history.Get())
    {
        ++counts[LevelIndex(message.eLevel)];
    }

    for (const ELogLevel eLevel : LEVELS)
    {
        bool& bShown = m_shownLevels[LevelIndex(eLevel)];
        // Shown levels are filled and in their colour, hidden ones only grey text.
        ImGui::PushStyleColor(ImGuiCol_Text, bShown ? LevelColour(eLevel) : palette::TEXT_DISABLED);
        ImGui::PushStyleColor(ImGuiCol_Button, bShown ? palette::WOOD_RAISED : ImVec4(0.0F, 0.0F, 0.0F, 0.0F));
        // The part after ### keeps the ID when the count changes.
        const std::string strLabel =
            std::format("{} {}###{}", LogLevelName(eLevel), counts[LevelIndex(eLevel)], LogLevelName(eLevel));
        if (ImGui::SmallButton(strLabel.c_str()))
        {
            bShown = !bShown;
        }
        ImGui::PopStyleColor(2);
        ImGui::SetItemTooltip(bShown ? "Click to hide these messages" : "Click to show these messages");
        ImGui::SameLine();
    }

    ImGui::SameLine(0.0F, ImGui::GetFontSize());
    if (ImGui::SmallButton("Clear"))
    {
        m_history.Clear();
        // Becomes the first line of the emptied list.
        LogDebug("Log panel cleared");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Copy"))
    {
        CopyShown();
    }
    ImGui::SetItemTooltip("Copies the shown messages, for example for a bug report");
}

void CLogPanel::DrawMessages()
{
    const auto& messages = m_history.Get();
    std::vector<int> shown;
    shown.reserve(messages.size());
    for (std::size_t uIndex = 0; uIndex < messages.size(); ++uIndex)
    {
        if (IsShown(messages[uIndex].eLevel))
        {
            shown.push_back(static_cast<int>(uIndex));
        }
    }

    // No saved settings: the widths fit the longest values, a saved older width
    // would cut them.
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                            ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingFixedFit |
                                            ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("messages", 3, TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    // Wide enough for the longest values, not only for the rows seen so far.
    ImGui::TableSetupColumn("Time (s)", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("00000.000").x);
    ImGui::TableSetupColumn("Level", ImGuiTableColumnFlags_WidthFixed,
                            ImGui::CalcTextSize(LogLevelName(ELogLevel::LEVEL_WARNING)).x);
    ImGui::TableSetupColumn("Message", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();

    // Follows new messages while the view is at the end.
    const bool bAtEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(shown.size()));
    while (clipper.Step())
    {
        for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
        {
            const SLogMessage& message = messages[static_cast<std::size_t>(shown[static_cast<std::size_t>(iRow)])];
            const ImVec4& colour = LevelColour(message.eLevel);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextColored(palette::TEXT_MUTED, "%s", FormatTime(message.iMilliseconds).c_str());
            ImGui::TableNextColumn();
            ImGui::TextColored(colour, "%s", LogLevelName(message.eLevel));
            ImGui::TableNextColumn();
            if (message.eLevel == ELogLevel::LEVEL_INFO)
            {
                ImGui::TextUnformatted(message.strText.c_str());
            }
            else
            {
                ImGui::PushStyleColor(ImGuiCol_Text, colour);
                ImGui::TextUnformatted(message.strText.c_str());
                ImGui::PopStyleColor();
            }
        }
    }
    if (m_bNewMessages && bAtEnd)
    {
        ImGui::SetScrollHereY(1.0F);
    }
    m_bNewMessages = false;
    ImGui::EndTable();
}

// The same lines as in the log file.
void CLogPanel::CopyShown() const
{
    std::string strText;
    std::size_t uCount = 0;
    for (const SLogMessage& message : m_history.Get())
    {
        if (IsShown(message.eLevel))
        {
            strText += FormatLogLine(message.iMilliseconds, message.eLevel, message.strText);
            ++uCount;
        }
    }
    ImGui::SetClipboardText(strText.c_str());
    LogDebug("Copied {} log messages to the clipboard", uCount);
}

} // namespace amber::explorer
