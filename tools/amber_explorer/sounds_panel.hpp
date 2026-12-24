/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sounds_panel.hpp
 * Purpose: The Sounds panel of the explorer: the sounds of the open audio
 *          archives as a table that can be searched and sorted.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/sound_collection.hpp"
#include "toolkit/sound_list.hpp"
#include "toolkit/sound_names.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace amber::explorer
{

// What plays, for the bar above the table.
struct SSoundPlayback
{
    // The sound that plays, nothing if none does.
    std::optional<toolkit::SSoundPlace> sound;
    double dPosition = 0.0;
    double dLength = 0.0;
    // False while there is no sound output.
    bool bAvailable = true;
};

// What the user asked for in the Sounds panel in this frame.
struct SSoundsRequest
{
    // Clicked a sound, also the selected one.
    bool bClicked = false;
    // Play the selected sound, from its start.
    bool bPlay = false;
    bool bStop = false;
    // Seconds from the start to go on from, clicked or dragged in the bar. With
    // nothing playing, bPlay comes with it.
    std::optional<double> seek;
};

class CSoundsPanel
{
public:
    // Shows the sounds of all archives of pSounds, nullptr when none is open.
    // pNames gives names and uses, nullptr if there are none. Both must stay
    // valid until the next call. To be called again when an archive was added;
    // the selection stays while its place exists.
    void SetSounds(const toolkit::CSoundCollection* pSounds, const toolkit::SSoundNames* pNames);

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // A double click, Enter or the Play button plays the selected sound, Space
    // plays or stops it.
    SSoundsRequest Draw(const char* szName, bool* pOpen, const SSoundPlayback& playback);

    std::optional<toolkit::SSoundPlace> GetSelected() const
    {
        return m_selected;
    }

    // Selects the sound at a place of the archives and scrolls to it, clearing
    // the search and the choice of the archive if they hide it.
    void Select(const toolkit::SSoundPlace& place);

private:
    // The choice of the archive, with more than one open.
    void DrawArchiveChoice();
    void DrawPlayer(const SSoundPlayback& playback, SSoundsRequest& request);
    void DrawTable(SSoundsRequest& request);
    void SortIfNeeded();
    void SortRows();
    void UpdateVisible();

    // The sound block of the selected sound, nullptr if none is selected or it
    // cannot be read.
    const formats::SSoundBlock* GetSelectedBlock() const;

    const toolkit::CSoundCollection* m_pSounds = nullptr;
    std::size_t m_uNamed = 0;
    // All rows, in the order of the table.
    std::vector<toolkit::SSoundRow> m_rows;
    // Positions in m_rows of the rows that pass the search.
    std::vector<std::size_t> m_visible;
    std::optional<toolkit::SSoundPlace> m_selected;
    bool m_bScrollToSelected = false;
    toolkit::ESoundColumn m_eSortColumn = toolkit::ESoundColumn::NAME;
    bool m_bSortAscending = true;
    char m_szSearch[128] = {};
    // Position of the only archive shown, nothing for all.
    std::optional<std::size_t> m_shownArchive;
    bool m_bFilterDirty = false;
    // Where the mouse dragged the position to last, so that holding it still
    // does not start the sound there again every frame.
    float m_flLastSeekX = -1.0F;
};

} // namespace amber::explorer
