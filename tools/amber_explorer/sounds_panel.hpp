/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sounds_panel.hpp
 * Purpose: The Sounds panel of the explorer: the sounds of the open audio
 *          archive as a table that can be searched and sorted.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/sound_list.hpp"
#include "toolkit/sound_names.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace amber::explorer
{

class CSoundsPanel
{
public:
    // Shows the sounds of pAudio, nullptr when no archive is open. pNames gives
    // names and uses, nullptr while the levels are still being read; then
    // bReadingNames says so above the table. Both must stay valid until the
    // next call. The selection stays if the archive stays.
    void SetAudio(const toolkit::SAudioFile* pAudio, const toolkit::SSoundNames* pNames, bool bReadingNames);

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // Returns true when the user clicked a sound, also the selected one.
    bool Draw(const char* szName, bool* pOpen);

    // Position of the selected sound in the directory of the archive.
    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

private:
    void DrawTable(bool& bClicked);
    void SortIfNeeded();
    void SortRows();
    void UpdateVisible();

    const toolkit::SAudioFile* m_pAudio = nullptr;
    bool m_bReadingNames = false;
    std::size_t m_uNamed = 0;
    // All rows, in the order of the table.
    std::vector<toolkit::SSoundRow> m_rows;
    // Positions in m_rows of the rows that pass the search.
    std::vector<std::size_t> m_visible;
    std::optional<std::size_t> m_selected;
    toolkit::ESoundColumn m_eSortColumn = toolkit::ESoundColumn::NAME;
    bool m_bSortAscending = true;
    char m_szSearch[128] = {};
    bool m_bFilterDirty = false;
};

} // namespace amber::explorer
