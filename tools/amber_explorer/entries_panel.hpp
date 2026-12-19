/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entries_panel.hpp
 * Purpose: The Entries panel of the explorer: the entries of the open
 *          container as a sortable table (ID, type, name, size; key and
 *          offset on demand), a search box and a filter by block type. A
 *          level file can also be shown as a tree of its placements by
 *          class. One entry can be selected.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "toolkit/entry_list.hpp"
#include "toolkit/level_tree.hpp"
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

    // The placements of the open level as a tree, which the view Level shows;
    // call after SetContainer. Without a tree (the level cannot be read)
    // strHint says why in the view Level.
    void SetLevelTree(std::optional<toolkit::SLevelTree> tree, std::string strHint);

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // Returns true when the user clicked an entry, also the selected one.
    bool Draw(const char* szName, bool* pOpen);

    // Position of the selected entry in the directory.
    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

    // The placement chosen in the view Level, as its position in the level
    // structure; nothing when the selection came from elsewhere or is a part of
    // its object.
    std::optional<std::size_t> GetSelectedPlacement() const
    {
        return m_selectedPlacement;
    }

    // Shows the view Level and selects the placement at uPlacement of the level
    // structure there, opening the path to it. Clears the search if it hides
    // the placement. Returns false if the level has no such placement.
    bool SelectPlacement(std::size_t uPlacement);

    // Selects nothing, neither in the table nor in the tree.
    void ClearSelection();

    // True once after a placement was double-clicked in the view Level, which
    // asks to fly there.
    bool TakeFlyRequest()
    {
        const bool bRequested = m_bFlyRequested;
        m_bFlyRequested = false;
        return bRequested;
    }

    // Selects the entry with this block ID and scrolls the table to it. Clears
    // the search and shows all types if the filter hides it. Returns false if
    // the file has no such entry.
    bool SelectById(std::uint32_t uId);

private:
    enum class EView
    {
        BLOCKS,
        LEVEL,
    };

    void DrawViewSwitch();
    void DrawFilter();
    void DrawTree(const toolkit::SLevelTree& tree, bool& bClicked);
    void UpdateTreeVisible();
    // Opens the branches above the node and scrolls the tree to it.
    void RevealNode(std::size_t uNode);
    // Selects in the tree the node of the entry chosen in the table, if the
    // entry is a part of an object.
    void SyncTreeToSelection();
    // Clears the search and the type filter if they hide the selected entry.
    void ShowSelectedRow();
    // Selects the entry of the block of the node; false if it has none.
    bool SelectNode(const toolkit::SLevelTree& tree, std::size_t uNode);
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

    // The view stays when the next file is opened, if that file has it.
    EView m_eView = EView::BLOCKS;
    // Whether the file is a level, which has the view Level.
    bool m_bLevel = false;
    std::optional<toolkit::SLevelTree> m_tree;
    std::string m_strLevelHint;
    // Per node of m_tree whether its branch is open; all closed at first.
    std::vector<bool> m_open;
    // Positions in the nodes of m_tree of the rows shown.
    std::vector<std::size_t> m_treeVisible;
    bool m_bTreeDirty = false;
    // The hits of the search in the tree, nothing without search text.
    std::optional<toolkit::SLevelTreeMatches> m_matches;
    bool m_bMatchesDirty = false;
    // Set by RevealNode; the tree scrolls to the node once.
    std::optional<std::size_t> m_scrollNode;
    std::optional<std::size_t> m_selectedNode;
    std::optional<std::size_t> m_selectedPlacement;
    bool m_bFlyRequested = false;
};

} // namespace amber::explorer
