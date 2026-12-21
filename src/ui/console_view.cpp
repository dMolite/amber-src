/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_view.cpp
 * Purpose: The window of the developer console, see console_view.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/console_view.hpp"

#include "core/console_line.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <algorithm>
#include <format>

namespace amber::ui
{

namespace
{

// The part of the picture the open console covers, without the suggestions.
constexpr float HEIGHT = 0.5F;
constexpr float BACKGROUND_ALPHA = 0.92F;
constexpr float SLIDE_SECONDS = 0.15F;
// Dear ImGui counts the time since it last drew anything, which may be long
// ago when the console opens.
constexpr float MAX_SLIDE_STEP_SECONDS = 1.0F / 30.0F;
constexpr std::size_t MAX_SUGGESTIONS = 8;
constexpr std::size_t MAX_TYPED_LINES = 100;

ImVec4 WithAlpha(ImVec4 color, float flAlpha)
{
    color.w = flAlpha;
    return color;
}

float TextWidth(const std::string& strText)
{
    return ImGui::CalcTextSize(strText.c_str()).x;
}

std::string_view TextOf(const ImGuiInputTextCallbackData& data)
{
    return {data.Buf, static_cast<std::size_t>(data.BufTextLen)};
}

std::string_view TextBeforeCursor(const ImGuiInputTextCallbackData& data)
{
    return TextOf(data).substr(0, static_cast<std::size_t>(data.CursorPos));
}

// Puts strText in place of what stands between uStart and uEnd, with the
// cursor behind it. Changes nothing if the line has no room for it.
void Replace(ImGuiInputTextCallbackData& data, std::size_t uStart, std::size_t uEnd, std::string_view strText)
{
    if (TextOf(data).size() - (uEnd - uStart) + strText.size() >= static_cast<std::size_t>(data.BufSize))
    {
        return;
    }
    const int iStart = static_cast<int>(uStart);
    data.DeleteChars(iStart, static_cast<int>(uEnd - uStart));
    data.InsertChars(iStart, strText.data(), strText.data() + strText.size());
    data.CursorPos = iStart + static_cast<int>(strText.size());
    data.SelectionStart = data.CursorPos;
    data.SelectionEnd = data.CursorPos;
}

} // namespace

CConsoleView::CConsoleView(CConsole& console, CLogHistory& history) : m_console(console), m_log(history)
{
}

void CConsoleView::Open()
{
    m_bOpen = true;
    m_bFocusChanged = true;
    m_log.ShowNewest();
    // The values shown may have changed since.
    m_hints = m_console.GetHints(m_strHinted);
    m_marked.reset();
}

void CConsoleView::Close()
{
    m_bOpen = false;
    m_bFocusChanged = true;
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

    ImGui::PushFont(m_pFont, 0.0F);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float flConsole = io.DisplaySize.y * HEIGHT;
    const float flTop = flConsole * (m_flSlide - 1.0F);
    ImGui::SetNextWindowPos(ImVec2(0.0F, flTop));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, flConsole));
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
        m_log.Draw(flConsole - 2.0F * style.WindowPadding.y - ImGui::GetFrameHeight() - style.ItemSpacing.y);
        DrawInput();
        const float flTextLeft = ImGui::GetItemRectMin().x + style.FramePadding.x;
        const float flLine = std::max(1.0F, ImGui::GetFontSize() / 9.0F);
        const float flBottom = flTop + flConsole;
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(0.0F, flBottom - flLine), ImVec2(io.DisplaySize.x, flBottom),
                                                  ImGui::GetColorU32(palette::BRASS));
        if (m_bOpen)
        {
            // Below the typed text.
            DrawHints(ImVec2(flTextLeft - style.WindowPadding.x, flBottom));
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(3);
    ImGui::PopFont();
}

void CConsoleView::DrawHints(const ImVec2& corner) const
{
    // The marked one stays in view.
    const std::vector<std::string>& vecSuggestions = m_hints.vecSuggestions;
    const std::size_t uFirst = m_marked && *m_marked >= MAX_SUGGESTIONS ? *m_marked + 1 - MAX_SUGGESTIONS : 0;
    const std::size_t uEnd = std::min(uFirst + MAX_SUGGESTIONS, vecSuggestions.size());

    std::vector<std::string> vecLines(vecSuggestions.begin() + static_cast<std::ptrdiff_t>(uFirst),
                                      vecSuggestions.begin() + static_cast<std::ptrdiff_t>(uEnd));
    if (vecSuggestions.size() > MAX_SUGGESTIONS)
    {
        vecLines.push_back(std::format("{} to {} of {}", uFirst + 1, uEnd, vecSuggestions.size()));
    }
    if (vecLines.empty())
    {
        return;
    }

    float flWidth = 0.0F;
    for (const std::string& strLine : vecLines)
    {
        flWidth = std::max(flWidth, TextWidth(strLine));
    }
    const ImVec2 padding = ImGui::GetStyle().WindowPadding;
    const float flLineHeight = ImGui::GetTextLineHeight();
    // A longer text ends at the edge of the picture.
    const ImVec2 end(std::min(corner.x + flWidth + 2.0F * padding.x, ImGui::GetIO().DisplaySize.x),
                     corner.y + static_cast<float>(vecLines.size()) * flLineHeight + 2.0F * padding.y);
    ImDrawList* pDrawList = ImGui::GetForegroundDrawList();
    pDrawList->AddRectFilled(corner, end, ImGui::GetColorU32(palette::WOOD_DARK));
    pDrawList->AddRect(corner, end, ImGui::GetColorU32(palette::BRASS));
    pDrawList->PushClipRect(corner, end);
    ImVec2 text(corner.x + padding.x, corner.y + padding.y);
    for (std::size_t i = 0; i < vecLines.size(); ++i)
    {
        const bool bMarked = m_marked == uFirst + i;
        if (bMarked)
        {
            pDrawList->AddRectFilled(ImVec2(corner.x + 1.0F, text.y), ImVec2(end.x - 1.0F, text.y + flLineHeight),
                                     ImGui::GetColorU32(ImGuiCol_TextSelectedBg));
        }
        const bool bCount = i == MAX_SUGGESTIONS;
        const ImVec4& color = bMarked ? palette::AMBER : (bCount ? palette::TEXT_DISABLED : palette::TEXT_BRIGHT);
        pDrawList->AddText(text, ImGui::GetColorU32(color), vecLines[i].c_str());
        text.y += flLineHeight;
    }
    pDrawList->PopClipRect();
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
    const bool bFocused = m_bOpen && (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) ||
                                      !ImGui::IsWindowFocused(ImGuiFocusedFlags_AnyWindow));
    if (bFocused && !ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
    {
        ImGui::SetKeyboardFocusHere();
        m_bInputRefocused = true;
    }
    // Dear ImGui hands over only Tab alone.
    m_bCompleteBackward = bFocused && ImGui::IsKeyChordPressed(ImGuiMod_Shift | ImGuiKey_Tab);

    // Enter would let go of the keyboard for some frames, and with it of what is
    // typed next. The setting counts for all input lines, so only during this one.
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigInputTextEnterKeepActive = true;
    constexpr ImGuiInputTextFlags INPUT_FLAGS =
        ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCompletion |
        ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackAlways;
    const bool bEntered = ImGui::InputTextWithHint("##line", "help explains the console", m_szInput.data(),
                                                   m_szInput.size(), INPUT_FLAGS, OnInput, this);
    io.ConfigInputTextEnterKeepActive = false;
    // Else Shift and Tab would leave the line.
    ImGui::SetItemKeyOwner(ImGuiKey_Tab);
    if (bEntered)
    {
        Submit();
    }
    if (!bFocused)
    {
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_PageUp))
    {
        m_log.ScrollPages(-1.0F);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_PageDown))
    {
        m_log.ScrollPages(1.0F);
    }
    // After the line, which copies itself if nothing in it is selected.
    if (m_log.HasSelection() && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C))
    {
        ImGui::SetClipboardText(m_log.GetSelectedText().c_str());
    }
}

void CConsoleView::Submit()
{
    const std::string strLine = m_szInput.data();
    m_console.Submit(strLine);
    m_log.ShowNewest();
    if (!strLine.empty() && (m_vecTyped.empty() || m_vecTyped.back() != strLine))
    {
        if (m_vecTyped.size() == MAX_TYPED_LINES)
        {
            m_vecTyped.erase(m_vecTyped.begin());
        }
        m_vecTyped.push_back(strLine);
    }
    m_uTypedShown = m_vecTyped.size();
    m_szInput.fill('\0');
    m_iCursor = 0;
    UpdateHints({});
}

int CConsoleView::OnInput(ImGuiInputTextCallbackData* pData)
{
    static_cast<CConsoleView*>(pData->UserData)->EditInput(*pData);
    return 0;
}

void CConsoleView::EditInput(ImGuiInputTextCallbackData& data)
{
    if (m_bInputRefocused)
    {
        // Dear ImGui selects the whole line, and typing would replace it.
        data.CursorPos = std::min(m_iCursor, data.BufTextLen);
        data.SelectionStart = data.CursorPos;
        data.SelectionEnd = data.CursorPos;
        m_bInputRefocused = false;
    }
    if (data.HasSelection())
    {
        // Only one of the two can be meant when copying.
        m_log.ClearSelection();
    }
    if (data.EventFlag == ImGuiInputTextFlags_CallbackHistory)
    {
        ShowTypedLine(data, data.EventKey == ImGuiKey_UpArrow);
    }
    else if (data.EventFlag == ImGuiInputTextFlags_CallbackCompletion || m_bCompleteBackward)
    {
        // What is typed in the same frame counts too.
        UpdateHints(TextBeforeCursor(data));
        Complete(data, !m_bCompleteBackward);
    }
    m_iCursor = data.CursorPos;
    UpdateHints(TextBeforeCursor(data));
}

void CConsoleView::Complete(ImGuiInputTextCallbackData& data, bool bForward)
{
    const std::vector<std::string>& vecSuggestions = m_hints.vecSuggestions;
    if (vecSuggestions.empty())
    {
        return;
    }
    const std::size_t uCount = vecSuggestions.size();
    const std::size_t uStart = m_hints.uWordStart;
    const auto uCursor = static_cast<std::size_t>(data.CursorPos);
    if (!m_marked)
    {
        if (uCount == 1)
        {
            Replace(data, uStart, uCursor, QuoteConsoleWord(vecSuggestions.front()) + " ");
            return;
        }
        const std::string strCommon = vecSuggestions.front().substr(0, m_hints.uCommon);
        // A part of a text with spaces would need an open quote.
        if (strCommon.size() > uCursor - uStart && QuoteConsoleWord(strCommon) == strCommon)
        {
            Replace(data, uStart, uCursor, strCommon);
            return;
        }
        m_marked = bForward ? 0 : uCount - 1;
    }
    else
    {
        m_marked = (*m_marked + (bForward ? 1 : uCount - 1)) % uCount;
    }
    Replace(data, uStart, uCursor, QuoteConsoleWord(vecSuggestions[*m_marked]));
    // The suggestions stay those for what was typed.
    m_strHinted = TextBeforeCursor(data);
}

void CConsoleView::ShowTypedLine(ImGuiInputTextCallbackData& data, bool bEarlier)
{
    if (m_uTypedShown == (bEarlier ? 0 : m_vecTyped.size()))
    {
        return;
    }
    if (m_uTypedShown == m_vecTyped.size())
    {
        m_strUnfinished = TextOf(data);
    }
    m_uTypedShown = bEarlier ? m_uTypedShown - 1 : m_uTypedShown + 1;
    Replace(data, 0, TextOf(data).size(),
            m_uTypedShown == m_vecTyped.size() ? m_strUnfinished : m_vecTyped[m_uTypedShown]);
}

void CConsoleView::UpdateHints(std::string_view strLine)
{
    if (strLine != m_strHinted)
    {
        m_strHinted = strLine;
        m_hints = m_console.GetHints(strLine);
        m_marked.reset();
    }
}

} // namespace amber::ui
