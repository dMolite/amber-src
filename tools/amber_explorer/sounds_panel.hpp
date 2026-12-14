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

// What plays, for the bar above the table.
struct SSoundPlayback
{
    // Position in the directory of the sound that plays, nothing if none does.
    std::optional<std::size_t> sound;
    double dPosition = 0.0;
    double dLength = 0.0;
    // False if the audio device cannot be used.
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
    // Shows the sounds of pAudio, nullptr when no archive is open. pNames gives
    // names and uses, nullptr if there are none. Both must stay valid until the
    // next call. The selection stays if the archive stays.
    void SetAudio(const toolkit::SAudioFile* pAudio, const toolkit::SSoundNames* pNames);

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // A double click, Enter or the Play button plays the selected sound, Space
    // plays or stops it.
    SSoundsRequest Draw(const char* szName, bool* pOpen, const SSoundPlayback& playback);

    // Position of the selected sound in the directory of the archive.
    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

    // Selects the first sound with the ID and scrolls to it, clearing the
    // search if it hides it. Returns false if the archive has no such sound.
    bool SelectById(std::uint32_t uSoundId);

private:
    void DrawPlayer(const SSoundPlayback& playback, SSoundsRequest& request);
    void DrawTable(SSoundsRequest& request);
    void SortIfNeeded();
    void SortRows();
    void UpdateVisible();

    const toolkit::SAudioFile* m_pAudio = nullptr;
    std::size_t m_uNamed = 0;
    // All rows, in the order of the table.
    std::vector<toolkit::SSoundRow> m_rows;
    // Positions in m_rows of the rows that pass the search.
    std::vector<std::size_t> m_visible;
    std::optional<std::size_t> m_selected;
    bool m_bScrollToSelected = false;
    toolkit::ESoundColumn m_eSortColumn = toolkit::ESoundColumn::NAME;
    bool m_bSortAscending = true;
    char m_szSearch[128] = {};
    bool m_bFilterDirty = false;
    // Where the mouse dragged the position to last, so that holding it still
    // does not start the sound there again every frame.
    float m_flLastSeekX = -1.0F;
};

} // namespace amber::explorer
