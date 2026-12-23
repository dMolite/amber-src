/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_view.hpp
 * Purpose: The window of the developer console: slides down over the upper
 *          half of the picture and shows the log above a line to type in, with
 *          suggestions below it.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/console.hpp"
#include "ui/console_log.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct ImFont;
struct ImGuiInputTextCallbackData;
struct ImVec2;

namespace amber
{

class CLogHistory;

namespace ui
{

class CConsoleView
{
public:
    // Both must outlive the view. The log has to reach the history, because
    // the console answers there.
    CConsoleView(CConsole& console, CLogHistory& history);

    // The font of the console; without one it uses that of the interface.
    void SetFont(ImFont* pFont)
    {
        m_pFont = pFont;
    }

    void Open();
    void Close();
    bool IsOpen() const
    {
        return m_bOpen;
    }
    // Also true while it slides shut; Draw is needed only while it is true.
    bool IsVisible() const
    {
        return m_bOpen || m_flSlide > 0.0F;
    }

    // Draws the window; the lines typed are submitted to the console and run
    // with its next RunPending.
    void Draw();

    CConsoleLog& GetLog()
    {
        return m_log;
    }

private:
    static constexpr std::size_t INPUT_SIZE = 256;

    void DrawInput();
    // Without them the arrow keys go through the earlier lines.
    bool AreHintsShown() const;
    // A box that is only as wide as its text, over everything else. The corner
    // is its upper left one. A click chooses a suggestion.
    void DrawHints(const ImVec2& corner);
    void Submit();

    // While the line is active, Dear ImGui hands it over once per frame.
    static int OnInput(ImGuiInputTextCallbackData* pData);
    void EditInput(ImGuiInputTextCallbackData& data);
    // Tab: completes the word before the cursor as far as all suggestions
    // agree, then goes through them.
    void Complete(ImGuiInputTextCallbackData& data, bool bForward);
    // Marks the next or previous suggestion and puts it into the line.
    void MarkNext(ImGuiInputTextCallbackData& data, bool bForward);
    // Puts a suggestion into the line, ready for what follows it.
    void Accept(ImGuiInputTextCallbackData& data, std::size_t uSuggestion) const;
    // Puts the line typed before or after the shown one into the input.
    void ShowTypedLine(ImGuiInputTextCallbackData& data, bool bEarlier);
    // strLine is the text before the cursor.
    void UpdateHints(std::string_view strLine);
    void SetHints(std::string_view strLine);

    CConsole& m_console;
    CConsoleLog m_log;
    ImFont* m_pFont = nullptr;
    bool m_bOpen = false;
    // Open or Close was called since the last Draw.
    bool m_bFocusChanged = false;
    // How far the window is down, from 0 to 1.
    float m_flSlide = 0.0F;

    std::array<char, INPUT_SIZE> m_szInput{};
    int m_iCursor = 0;
    // The line gets the keyboard back without a click into it.
    bool m_bInputRefocused = false;
    // Shift and Tab were pressed.
    bool m_bCompleteBackward = false;

    // Earlier lines, the newest last, and which of them is shown; behind the
    // last one comes the line being typed.
    std::vector<std::string> m_vecTyped;
    std::size_t m_uTypedShown = 0;
    std::string m_strUnfinished;

    SConsoleHints m_hints;
    // The text the hints belong to, and the suggestion that Tab or an arrow key
    // has put into it.
    std::string m_strHinted;
    std::optional<std::size_t> m_marked;
    // An earlier line is shown and not edited yet. It gets no suggestions, so
    // that the arrow keys go on to the next one.
    bool m_bTypedLineShown = false;
    // The suggestion in the first row of the box.
    std::size_t m_uFirstHint = 0;
    // Clicked with the mouse. The line takes it over once it has the keyboard
    // again.
    std::optional<std::size_t> m_clicked;
};

} // namespace ui

} // namespace amber
