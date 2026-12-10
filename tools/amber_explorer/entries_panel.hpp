/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entries_panel.hpp
 * Purpose: The Entries panel of the explorer: the entries of the open
 *          container as a sortable table (ID, type, name, size; key and
 *          offset on demand), a search box and a filter by block type. One
 *          entry can be selected.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "toolkit/entry_list.hpp"
#include "toolkit/scene_blocks.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace amber::explorer
{

class CEntriesPanel
{
public:
    // Shows the entries of pContainer, which must stay valid until the next
    // call; nullptr when no file is open. strFileName is shown above the table.
    void SetContainer(const formats::CContainer* pContainer, std::string strFileName);

    // The scene of the open .scn file, which names its blocks and gives their
    // kind; call after SetContainer. Without names (no level file beside the
    // scene) strHint says why above the table.
    void SetScene(const toolkit::SSceneIndex& scene, std::string strHint);

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // Returns true when the user clicked an entry, also the selected one.
    bool Draw(const char* szName, bool* pOpen);

    // Position of the selected entry in the directory.
    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

    // Selects the entry with this block ID and scrolls the table to it. Clears
    // the search and shows all types if the filter hides it. Returns false if
    // the file has no such entry.
    bool SelectById(std::uint32_t uId);

private:
    void DrawFilter();
    void DrawTable(bool& bClicked);
    void SortIfNeeded();
    void SortRows();
    void UpdateVisible();

    const formats::CContainer* m_pContainer = nullptr;
    std::string m_strFileName;
    // A .scn file shows the columns Resolved name and Kind.
    bool m_bScene = false;
    std::string m_strSceneHint;
    // All rows, in the order of the table.
    std::vector<toolkit::SEntryRow> m_rows;
    // Positions in m_rows of the rows that pass the filter.
    std::vector<std::size_t> m_visible;
    std::optional<std::size_t> m_selected;
    // Set by SelectById; the table scrolls to the selected row once.
    bool m_bScrollToSelected = false;
    // The order of m_rows; a new file gets the same order right away.
    toolkit::EEntryColumn m_eSortColumn = toolkit::EEntryColumn::ID;
    bool m_bSortAscending = true;

    char m_szSearch[128] = {};
    // The types of the file and whether each is shown, in the same order.
    std::vector<toolkit::STypeCount> m_typeCounts;
    std::vector<bool> m_typeShown;
    bool m_bFilterDirty = false;
};

} // namespace amber::explorer
