/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    textures_panel.hpp
 * Purpose: The Textures panel of the explorer: the textures of the open level
 *          as a table that can be searched and sorted.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/texture_list.hpp"
#include "toolkit/textures.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace amber::explorer
{

// What the bar above the table says when names or texture files are missing.
struct STexturesHint
{
    enum class EKind
    {
        NONE,
        // Texture files, but no materials to name them, like a .scn.
        NO_MATERIALS,
        NO_FILES,
        NOT_MATCHED,
        // The textures are still read in the background.
        LOADING,
        // Reading them in the background was canceled.
        CANCELED,
    };
    EKind eKind = EKind::NONE;
    // File name of the level beside the open file that can give the names;
    // empty if there is none.
    std::string strLevelBeside;
};

// What the user asked for in the Textures panel in this frame.
struct STexturesRequest
{
    // Clicked a texture, also the selected one.
    bool bClicked = false;
    bool bUseLevelBeside = false;
    bool bChooseLevel = false;
    bool bChooseTextureFiles = false;
};

class CTexturesPanel
{
public:
    // Shows the textures of pTextures, which must stay valid until the next
    // call; nullptr when no file is open or it has no texture files. hint says
    // what is missing.
    void SetTextures(const toolkit::SLevelTextures* pTextures, STexturesHint hint);

    // Draws the panel as window szName; pOpen is cleared by its close button.
    STexturesRequest Draw(const char* szName, bool* pOpen);

    // Position of the selected texture in the list of the level.
    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

    // Selects the texture with this ID and scrolls the table to it, clearing the
    // search if it hides it. Returns false if the level has no such texture.
    bool SelectById(std::uint32_t uTextureId);

private:
    void DrawHint(STexturesRequest& request) const;
    void DrawTable(bool& bClicked);
    void SortIfNeeded();
    void SortRows();
    void UpdateVisible();

    const toolkit::SLevelTextures* m_pTextures = nullptr;
    STexturesHint m_hint;
    // All rows, in the order of the table.
    std::vector<toolkit::STextureRow> m_rows;
    // Positions in m_rows of the rows that pass the search.
    std::vector<std::size_t> m_visible;
    std::optional<std::size_t> m_selected;
    bool m_bScrollToSelected = false;
    toolkit::ETextureColumn m_eSortColumn = toolkit::ETextureColumn::NAME;
    bool m_bSortAscending = true;
    char m_szSearch[128] = {};
    bool m_bFilterDirty = false;
};

} // namespace amber::explorer
