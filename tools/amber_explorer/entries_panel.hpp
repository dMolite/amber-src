/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entries_panel.hpp
 * Purpose: The Entries panel of the explorer: the entries of the open
 *          container as a sortable table (ID, type, name, size; key and
 *          offset on demand). One entry can be selected.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "toolkit/entry_list.hpp"

#include <cstddef>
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

    // Draws the panel as window szName; pOpen is cleared by its close button.
    void Draw(const char* szName, bool* pOpen);

    // Position of the selected entry in the directory.
    std::optional<std::size_t> GetSelected() const
    {
        return m_selected;
    }

private:
    void DrawTable();
    void SortIfNeeded();

    const formats::CContainer* m_pContainer = nullptr;
    std::string m_strFileName;
    std::vector<toolkit::SEntryRow> m_rows;
    std::optional<std::size_t> m_selected;
    bool m_bSortPending = false;
};

} // namespace amber::explorer
