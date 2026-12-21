/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_log.cpp
 * Purpose: The log in the console window, see console_log.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/console_log.hpp"

#include "core/console.hpp"
#include "core/log_history.hpp"
#include "formats/text.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <algorithm>

namespace amber::ui
{

namespace
{

// Above this the rows are built anew from the messages still kept.
constexpr std::size_t MAX_ROWS = 10000;
// How fast the log scrolls while text is selected beyond its edge: per second
// this many times the distance of the mouse.
constexpr float EDGE_SCROLL_SPEED = 10.0F;

// The width of strText from uStart to uEnd.
float TextWidth(const std::string& strText, std::size_t uStart, std::size_t uEnd)
{
    return ImGui::CalcTextSize(strText.data() + uStart, strText.data() + uEnd).x;
}

} // namespace

CConsoleLog::CConsoleLog(CLogHistory& history) : m_history(history)
{
}

void CConsoleLog::Clear()
{
    m_history.Clear();
    m_bRowsValid = false;
}

void CConsoleLog::ShowDebugMessages(bool bShow)
{
    m_bShowDebug = bShow;
    m_bRowsValid = false;
}

void CConsoleLog::Draw(float flHeight)
{
    // The scrollbar always stays, so that the width does not change with it.
    if (ImGui::BeginChild("log", ImVec2(0.0F, flHeight), ImGuiChildFlags_None,
                          ImGuiWindowFlags_AlwaysVerticalScrollbar))
    {
        const float flWidth = std::max(ImGui::GetContentRegionAvail().x, 1.0F);
        const bool bAtEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();
        const bool bChanged = UpdateRows(flWidth);
        UpdateSelection(ImGui::GetCursorScreenPos(), flWidth);

        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0F, 0.0F));
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(m_vecRows.size()));
        while (clipper.Step())
        {
            for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
            {
                DrawRow(static_cast<std::size_t>(iRow));
            }
        }
        ImGui::PopStyleVar();

        // The text stays below the mouse while it is selected.
        if (m_bShowNewest || (bChanged && bAtEnd && !m_bSelecting))
        {
            ImGui::SetScrollHereY(1.0F);
        }
        else if (m_flScrollPages != 0.0F)
        {
            // One row of the last page stays in view.
            const float flPage = ImGui::GetWindowHeight() - ImGui::GetTextLineHeight();
            ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() + m_flScrollPages * flPage, 0.0F, ImGui::GetScrollMaxY()));
        }
        m_bShowNewest = false;
        m_flScrollPages = 0.0F;
    }
    ImGui::EndChild();
}

void CConsoleLog::DrawRow(std::size_t uRow) const
{
    const SRow& row = m_vecRows[uRow];
    if (const auto [uStart, uEnd] = SelectedPart(uRow); uStart != uEnd)
    {
        const ImVec2 corner = ImGui::GetCursorScreenPos();
        const float flLeft = corner.x + TextWidth(row.strText, 0, uStart);
        ImGui::GetWindowDrawList()->AddRectFilled(
            ImVec2(flLeft, corner.y),
            ImVec2(flLeft + TextWidth(row.strText, uStart, uEnd), corner.y + ImGui::GetTextLineHeight()),
            ImGui::GetColorU32(ImGuiCol_TextSelectedBg));
    }
    ImGui::PushStyleColor(ImGuiCol_Text, row.bTyped ? palette::TEXT_BRIGHT : LogLevelColor(row.eLevel));
    ImGui::TextUnformatted(row.strText.c_str());
    ImGui::PopStyleColor();
}

bool CConsoleLog::UpdateRows(float flWidth)
{
    const std::size_t uNew = m_history.Update();
    // Usually only the new messages are split into rows, because splitting all
    // takes some milliseconds. The rows of messages the history has dropped stay
    // until there are too many.
    const bool bAll = !m_bRowsValid || flWidth != m_flRowWidth || m_vecRows.size() > MAX_ROWS;
    if (!bAll && uNew == 0)
    {
        return false;
    }
    if (bAll)
    {
        m_vecRows.clear();
        m_flRowWidth = flWidth;
        m_bRowsValid = true;
        // The rows it points to are gone.
        m_selectionStart = {};
        m_selectionEnd = {};
        m_bSelecting = false;
    }
    const auto& messages = m_history.Get();
    for (std::size_t i = bAll ? 0 : messages.size() - uNew; i < messages.size(); ++i)
    {
        AddRows(messages[i]);
    }
    return true;
}

void CConsoleLog::AddRows(const SLogMessage& message)
{
    if (message.eLevel == ELogLevel::LEVEL_DEBUG && !m_bShowDebug)
    {
        return;
    }
    const bool bTyped = message.strText.starts_with(CConsole::PROMPT);
    const char* pText = message.strText.c_str();
    const char* pEnd = pText + message.strText.size();
    bool bContinued = false;
    // Once for an empty message as well.
    do
    {
        const char* pWrap = ImGui::GetFont()->CalcWordWrapPosition(ImGui::GetFontSize(), pText, pEnd, m_flRowWidth);
        // The spaces between two rows end the first one, so that a copy has them.
        pWrap = std::find_if(pWrap, pEnd, [](char cCharacter) { return cCharacter != ' '; });
        m_vecRows.push_back({std::string(pText, pWrap), message.eLevel, bTyped, bContinued});
        const bool bLineBreak = pWrap != pEnd && *pWrap == '\n';
        pText = bLineBreak ? pWrap + 1 : pWrap;
        bContinued = !bLineBreak;
    } while (pText != pEnd);
}

void CConsoleLog::UpdateSelection(const ImVec2& origin, float flWidth)
{
    const ImVec2 mouse = ImGui::GetMousePos();
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        // The line to type in is usually active. The scrollbar is no text.
        m_bSelecting = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
                       mouse.x < origin.x + flWidth && !m_vecRows.empty();
        if (m_bSelecting)
        {
            m_selectionStart = PositionAt(mouse, origin);
            m_selectionEnd = m_selectionStart;
        }
    }
    if (!m_bSelecting)
    {
        return;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        m_bSelecting = false;
        return;
    }
    m_selectionEnd = PositionAt(mouse, origin);
    const float flTop = ImGui::GetWindowPos().y;
    const float flBottom = flTop + ImGui::GetWindowHeight();
    const float flOutside = mouse.y - std::clamp(mouse.y, flTop, flBottom);
    if (flOutside != 0.0F)
    {
        ImGui::SetScrollY(std::clamp(ImGui::GetScrollY() + flOutside * EDGE_SCROLL_SPEED * ImGui::GetIO().DeltaTime,
                                     0.0F, ImGui::GetScrollMaxY()));
    }
}

CConsoleLog::STextPosition CConsoleLog::PositionAt(const ImVec2& point, const ImVec2& origin) const
{
    if (point.y < origin.y)
    {
        return {};
    }
    const auto uRow = static_cast<std::size_t>((point.y - origin.y) / ImGui::GetTextLineHeight());
    if (uRow >= m_vecRows.size())
    {
        return {.uRow = m_vecRows.size() - 1, .uColumn = m_vecRows.back().strText.size()};
    }
    const std::string& strText = m_vecRows[uRow].strText;
    float flLeft = origin.x;
    std::size_t uColumn = 0;
    while (uColumn < strText.size())
    {
        std::size_t uNext = uColumn + 1;
        while (uNext < strText.size() && formats::IsInsideCharacter(strText[uNext]))
        {
            ++uNext;
        }
        const float flCharacter = TextWidth(strText, uColumn, uNext);
        if (point.x < flLeft + flCharacter / 2.0F)
        {
            break;
        }
        flLeft += flCharacter;
        uColumn = uNext;
    }
    return {.uRow = uRow, .uColumn = uColumn};
}

std::pair<std::size_t, std::size_t> CConsoleLog::SelectedPart(std::size_t uRow) const
{
    const auto [first, last] = std::minmax(m_selectionStart, m_selectionEnd);
    if (uRow < first.uRow || uRow > last.uRow)
    {
        return {0, 0};
    }
    return {uRow == first.uRow ? first.uColumn : 0, uRow == last.uRow ? last.uColumn : m_vecRows[uRow].strText.size()};
}

std::string CConsoleLog::GetSelectedText() const
{
    std::string strSelected;
    if (!HasSelection())
    {
        return strSelected;
    }
    const auto [uFirst, uLast] = std::minmax(m_selectionStart.uRow, m_selectionEnd.uRow);
    for (std::size_t uRow = uFirst; uRow <= uLast; ++uRow)
    {
        const SRow& row = m_vecRows[uRow];
        if (uRow != uFirst && !row.bContinued)
        {
            strSelected += '\n';
        }
        const auto [uStart, uEnd] = SelectedPart(uRow);
        strSelected.append(row.strText, uStart, uEnd - uStart);
    }
    return strSelected;
}

} // namespace amber::ui
