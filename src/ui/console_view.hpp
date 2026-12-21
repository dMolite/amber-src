/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_view.hpp
 * Purpose: The window of the developer console: slides down over the upper
 *          half of the picture and shows the log above a line to type in.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/log.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

struct ImFont;

namespace amber
{

class CConsole;
class CLogHistory;
struct SLogMessage;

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

    // Forgets all messages.
    void Clear();

    // Debug messages are shown at first in debug builds only, as in the log.
    void ShowDebugMessages(bool bShow);
    bool AreDebugMessagesShown() const
    {
        return m_bShowDebug;
    }

private:
    static constexpr std::size_t INPUT_SIZE = 256;

    // One line on the screen; a long message takes several.
    struct SRow
    {
        std::string strText;
        ELogLevel eLevel = ELogLevel::LEVEL_INFO;
        // A line that was typed in, not an answer.
        bool bTyped = false;
    };

    void DrawRows();
    void DrawInput();
    // Takes over the new messages and returns whether the rows changed.
    bool UpdateRows(float flWidth);
    void AddRows(const SLogMessage& message);

    CConsole& m_console;
    CLogHistory& m_history;
    ImFont* m_pFont = nullptr;
    bool m_bOpen = false;
    // Open or Close was called since the last Draw.
    bool m_bFocusChanged = false;
    // How far the window is down, from 0 to 1.
    float m_flSlide = 0.0F;
    bool m_bShowDebug = DEBUG_BUILD;
    std::vector<SRow> m_vecRows;
    // What the rows were built for.
    float m_flRowWidth = 0.0F;
    bool m_bRowsValid = false;
    // Scrolls to the newest line, wherever the view is.
    bool m_bShowNewest = false;
    std::array<char, INPUT_SIZE> m_szInput{};
};

} // namespace ui

} // namespace amber
