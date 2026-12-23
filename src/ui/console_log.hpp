/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    console_log.hpp
 * Purpose: The log in the window of the developer console: wrapped into rows,
 *          colored by level, and with text that can be selected and copied.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/log.hpp"

#include <compare>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

struct ImVec2;

namespace amber
{

class CLogHistory;
struct SLogMessage;

namespace ui
{

class CConsoleLog
{
public:
    // The history must outlive this.
    explicit CConsoleLog(CLogHistory& history);

    // Draws the log over the whole width of the window. Holding the left mouse
    // button selects text.
    void Draw(float flHeight);

    // Scrolls with the next Draw: to the newest message, or by pages, up if
    // flPages is negative. New messages are followed while the end is shown.
    void ShowNewest()
    {
        m_bShowNewest = true;
    }
    void ScrollPages(float flPages)
    {
        m_flScrollPages += flPages;
    }

    // Forgets all messages.
    void Clear();

    // Debug messages are shown at first in debug builds only, as in the log.
    void ShowDebugMessages(bool bShow);
    bool AreDebugMessagesShown() const
    {
        return m_bShowDebug;
    }

    bool HasSelection() const
    {
        return m_selectionStart != m_selectionEnd;
    }
    void ClearSelection()
    {
        m_selectionEnd = m_selectionStart;
    }
    // As it was logged, without the line breaks that only wrap a long message.
    std::string GetSelectedText() const;

private:
    // One line on the screen; a long message takes several.
    struct SRow
    {
        std::string strText;
        ELogLevel eLevel = ELogLevel::LEVEL_INFO;
        // A line that was typed in, not an answer.
        bool bTyped = false;
        // Goes on with the line of the row before.
        bool bContinued = false;
    };
    // Between two characters.
    struct STextPosition
    {
        std::size_t uRow = 0;
        std::size_t uColumn = 0;
        auto operator<=>(const STextPosition&) const = default;
    };

    // Takes over the new messages and returns whether the rows changed.
    bool UpdateRows(float flWidth);
    void AddRows(const SLogMessage& message);
    // origin is where the first row begins on the screen, also if it is
    // scrolled out of view.
    void UpdateSelection(const ImVec2& origin, float flWidth);
    void DrawRow(std::size_t uRow) const;
    // The one closest to a point on the screen.
    STextPosition PositionAt(const ImVec2& point, const ImVec2& origin) const;
    // The part of a row that is selected, from the first to behind the last
    // character.
    std::pair<std::size_t, std::size_t> SelectedPart(std::size_t uRow) const;

    CLogHistory& m_history;
    bool m_bShowDebug = DEBUG_BUILD;
    std::vector<SRow> m_vecRows;
    // What the rows were built for.
    float m_flRowWidth = 0.0F;
    bool m_bRowsValid = false;
    bool m_bShowNewest = false;
    float m_flScrollPages = 0.0F;
    // Where the mouse button went down and where the mouse was last, so the end
    // may lie before the start.
    STextPosition m_selectionStart;
    STextPosition m_selectionEnd;
    bool m_bSelecting = false;
};

} // namespace ui

} // namespace amber
