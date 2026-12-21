/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_view.cpp
 * Purpose: The window of the developer console, see console_view.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/console_view.hpp"

#include "core/console.hpp"
#include "core/log_history.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <algorithm>

namespace amber::ui
{

namespace
{

// The part of the picture the open console covers.
constexpr float HEIGHT = 0.5F;
constexpr float BACKGROUND_ALPHA = 0.92F;
constexpr float SLIDE_SECONDS = 0.15F;
// Dear ImGui counts the time since it last drew anything, which may be long
// ago when the console opens.
constexpr float MAX_SLIDE_STEP_SECONDS = 1.0F / 30.0F;
// Above this the rows are built anew from the messages still kept.
constexpr std::size_t MAX_ROWS = 10000;

ImVec4 WithAlpha(ImVec4 color, float flAlpha)
{
    color.w = flAlpha;
    return color;
}

} // namespace

CConsoleView::CConsoleView(CConsole& console, CLogHistory& history) : m_console(console), m_history(history)
{
}

void CConsoleView::Open()
{
    m_bOpen = true;
    m_bFocusChanged = true;
    m_bShowNewest = true;
}

void CConsoleView::Close()
{
    m_bOpen = false;
    m_bFocusChanged = true;
}

void CConsoleView::Clear()
{
    m_history.Clear();
    m_bRowsValid = false;
}

void CConsoleView::ShowDebugMessages(bool bShow)
{
    m_bShowDebug = bShow;
    m_bRowsValid = false;
}

void CConsoleView::Draw()
{
    const ImGuiIO& io = ImGui::GetIO();
    const float flStep = std::min(io.DeltaTime, MAX_SLIDE_STEP_SECONDS) / SLIDE_SECONDS;
    m_flSlide = std::clamp(m_flSlide + (m_bOpen ? flStep : -flStep), 0.0F, 1.0F);

    if (m_bFocusChanged)
    {
        if (m_bOpen)
        {
            ImGui::SetNextWindowFocus();
        }
        else
        {
            // Takes the keyboard from the input line.
            ImGui::SetWindowFocus(nullptr);
        }
        m_bFocusChanged = false;
    }

    const ImVec2 size(io.DisplaySize.x, io.DisplaySize.y * HEIGHT);
    const float flTop = size.y * (m_flSlide - 1.0F);
    ImGui::SetNextWindowPos(ImVec2(0.0F, flTop));
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, WithAlpha(palette::WOOD_DEEP, BACKGROUND_ALPHA));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, palette::WOOD_DARK);
    ImGui::PushStyleColor(ImGuiCol_Border, palette::BRASS);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0F);
    constexpr ImGuiWindowFlags WINDOW_FLAGS = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                              ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse;
    if (ImGui::Begin("##console", nullptr, WINDOW_FLAGS))
    {
        ImGui::PushFont(m_pFont, 0.0F);
        DrawRows();
        DrawInput();
        ImGui::PopFont();
        const float flLine = std::max(1.0F, ImGui::GetFontSize() / 9.0F);
        const float flBottom = flTop + size.y;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0.0F, flBottom - flLine), ImVec2(size.x, flBottom),
                                                  ImGui::GetColorU32(palette::BRASS));
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(3);
}

void CConsoleView::DrawRows()
{
    const float flInputHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
    // The scrollbar always stays, so that the width does not change with it.
    if (ImGui::BeginChild("rows", ImVec2(0.0F, -flInputHeight), ImGuiChildFlags_None,
                          ImGuiWindowFlags_AlwaysVerticalScrollbar))
    {
        const float flWidth = std::max(ImGui::GetContentRegionAvail().x, 1.0F);
        // Follows new messages while the view is at the end.
        const bool bAtEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();
        const bool bChanged = UpdateRows(flWidth);

        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0F, 0.0F));
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(m_vecRows.size()));
        while (clipper.Step())
        {
            for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
            {
                const SRow& row = m_vecRows[static_cast<std::size_t>(iRow)];
                ImGui::PushStyleColor(ImGuiCol_Text, row.bTyped ? palette::TEXT_BRIGHT : LogLevelColor(row.eLevel));
                ImGui::TextUnformatted(row.strText.c_str());
                ImGui::PopStyleColor();
            }
        }
        ImGui::PopStyleVar();
        if (m_bShowNewest || (bChanged && bAtEnd))
        {
            ImGui::SetScrollHereY(1.0F);
            m_bShowNewest = false;
        }
    }
    ImGui::EndChild();
}

bool CConsoleView::UpdateRows(float flWidth)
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
    }
    const auto& messages = m_history.Get();
    for (std::size_t i = bAll ? 0 : messages.size() - uNew; i < messages.size(); ++i)
    {
        AddRows(messages[i]);
    }
    return true;
}

void CConsoleView::AddRows(const SLogMessage& message)
{
    if (message.eLevel == ELogLevel::LEVEL_DEBUG && !m_bShowDebug)
    {
        return;
    }
    const bool bTyped = message.strText.starts_with(CConsole::PROMPT);
    const char* pText = message.strText.c_str();
    const char* pEnd = pText + message.strText.size();
    // Once for an empty message as well.
    do
    {
        const char* pWrap = ImGui::GetFont()->CalcWordWrapPosition(ImGui::GetFontSize(), pText, pEnd, m_flRowWidth);
        m_vecRows.push_back({std::string(pText, pWrap), message.eLevel, bTyped});
        pText = pWrap;
        // What separated the two rows belongs to neither.
        if (pText != pEnd && *pText == '\n')
        {
            ++pText;
        }
        else
        {
            pText = std::find_if(pText, pEnd, [](char cCharacter) { return cCharacter != ' '; });
        }
    } while (pText != pEnd);
}

void CConsoleView::DrawInput()
{
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(palette::AMBER, "]");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0F);
    // Whatever is typed belongs into the line, also after a line was sent or
    // something else in the console was clicked. Another window keeps the
    // keyboard once it was clicked.
    const bool bFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) ||
                          !ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow);
    if (m_bOpen && bFocused && !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        ImGui::SetKeyboardFocusHere();
    }
    // Enter would let go of the keyboard for some frames, and with it of what is
    // typed next. The setting counts for all input lines, so only during this one.
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigInputTextEnterKeepActive = true;
    const bool bEntered = ImGui::InputTextWithHint("##line", "help explains the console", m_szInput.data(),
                                                   m_szInput.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    io.ConfigInputTextEnterKeepActive = false;
    if (bEntered)
    {
        m_console.Submit(m_szInput.data());
        m_szInput.fill('\0');
        m_bShowNewest = true;
    }
}

} // namespace amber::ui
