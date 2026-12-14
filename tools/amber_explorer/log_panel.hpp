/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    log_panel.hpp
 * Purpose: The Log panel of the explorer: the messages of the engine log with
 *          time and level, a filter by level, Clear and Copy.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/log_history.hpp"

#include <array>

namespace amber::explorer
{

class CLogPanel
{
public:
    explicit CLogPanel(CLogHistory& history) : m_history(history)
    {
    }

    // Takes over the new messages; call once per frame, also while the panel
    // is closed.
    void Update();

    // Draws the panel as window szName; pOpen is cleared by its close button.
    void Draw(const char* szName, bool* pOpen);

private:
    void DrawToolbar();
    void DrawMessages();
    void CopyShown() const;
    bool IsShown(ELogLevel eLevel) const;

    CLogHistory& m_history;
    // Shown levels, in the order of ELogLevel.
    std::array<bool, 4> m_shownLevels = {true, true, true, true};
    bool m_bNewMessages = false;
};

} // namespace amber::explorer
