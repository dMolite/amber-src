/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entries_panel.cpp
 * Purpose: The Entries panel of the explorer, see entries_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "entries_panel.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "theme.hpp"

#include <imgui.h>

#include <cstdio>
#include <iterator>
#include <utility>

namespace amber::explorer
{

namespace
{

using toolkit::EEntryColumn;

// The column ID that Dear ImGui reports for sorting is the EEntryColumn.
struct SColumn
{
    const char* szName;
    EEntryColumn eColumn;
    ImGuiTableColumnFlags flags;
    // Text that sets the first width; nullptr for the column that takes the rest.
    const char* szWidthSample;
};

constexpr SColumn COLUMNS[] = {
    // The ID column holds the selection, so it cannot be hidden.
    {"ID", EEntryColumn::ID, ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_NoHide, "00000000"},
    {"Type", EEntryColumn::TYPE, ImGuiTableColumnFlags_None, "value table"},
    {"Name", EEntryColumn::NAME, ImGuiTableColumnFlags_WidthStretch, nullptr},
    {"Key", EEntryColumn::KEY, ImGuiTableColumnFlags_DefaultHide, "00000000"},
    {"Offset", EEntryColumn::OFFSET, ImGuiTableColumnFlags_DefaultHide, "000000000"},
    {"Size", EEntryColumn::SIZE, ImGuiTableColumnFlags_None, "000000000"},
};

const char* ColumnName(EEntryColumn eColumn)
{
    for (const SColumn& column : COLUMNS)
    {
        if (column.eColumn == eColumn)
        {
            return column.szName;
        }
    }
    return "index";
}

void DrawCell(const toolkit::SEntryRow& row, EEntryColumn eColumn)
{
    switch (eColumn)
    {
        case EEntryColumn::TYPE:
            if (const char* szType = formats::BlockTypeName(row.uType))
            {
                ImGui::TextUnformatted(szType);
            }
            else
            {
                ImGui::TextColored(palette::TEXT_MUTED, "%08X", row.uType);
            }
            break;
        case EEntryColumn::NAME:
            if (!row.bNamed)
            {
                ImGui::TextColored(palette::TEXT_DISABLED, "(no name)");
            }
            else if (row.strName.empty())
            {
                ImGui::TextColored(palette::TEXT_DISABLED, "(empty name)");
            }
            else
            {
                ImGui::TextUnformatted(row.strName.c_str());
            }
            break;
        case EEntryColumn::KEY:
            ImGui::Text("%08X", row.uKey);
            break;
        case EEntryColumn::OFFSET:
            ImGui::Text("%u", row.uOffset);
            break;
        case EEntryColumn::SIZE:
            ImGui::Text("%u", row.uSize);
            break;
        case EEntryColumn::ID:
        case EEntryColumn::INDEX:
            break;
    }
}

} // namespace

void CEntriesPanel::SetContainer(const formats::CContainer* pContainer, std::string strFileName)
{
    m_pContainer = pContainer;
    m_strFileName = std::move(strFileName);
    m_rows = pContainer != nullptr ? toolkit::BuildEntryRows(*pContainer) : std::vector<toolkit::SEntryRow>();
    m_selected.reset();
    // The rows come in directory order; the chosen order applies again.
    m_bSortPending = true;
}

void CEntriesPanel::Draw(const char* szName, bool* pOpen)
{
    if (ImGui::Begin(szName, pOpen))
    {
        if (m_pContainer == nullptr)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "No file open");
        }
        else
        {
            ImGui::TextUnformatted(m_strFileName.c_str());
            ImGui::SameLine();
            ImGui::TextColored(palette::TEXT_MUTED, "%zu entries", m_rows.size());
            DrawTable();
        }
    }
    ImGui::End();
}

// Sorts when the user clicked a header, and once for a new file.
void CEntriesPanel::SortIfNeeded()
{
    ImGuiTableSortSpecs* pSpecs = ImGui::TableGetSortSpecs();
    if (pSpecs == nullptr || (!pSpecs->SpecsDirty && !m_bSortPending) || pSpecs->SpecsCount == 0)
    {
        return;
    }
    m_bSortPending = false;
    const ImGuiTableColumnSortSpecs& spec = pSpecs->Specs[0];
    const auto eColumn = static_cast<EEntryColumn>(spec.ColumnUserID);
    const bool bAscending = spec.SortDirection != ImGuiSortDirection_Descending;
    const CStopwatch sortTime;
    toolkit::SortEntryRows(m_rows, eColumn, bAscending);
    LogDebug("Sorted {} entries by {}, {}, in {:.1f} ms", m_rows.size(), ColumnName(eColumn),
             bAscending ? "ascending" : "descending", sortTime.GetMilliseconds());
    pSpecs->SpecsDirty = false;
}

void CEntriesPanel::DrawTable()
{
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                            ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable |
                                            ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable |
                                            ImGuiTableFlags_Sortable | ImGuiTableFlags_SizingFixedFit;
    if (!ImGui::BeginTable("entries", static_cast<int>(std::size(COLUMNS)), TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    for (const SColumn& column : COLUMNS)
    {
        const float flWidth = column.szWidthSample != nullptr ? ImGui::CalcTextSize(column.szWidthSample).x : 0.0F;
        ImGui::TableSetupColumn(column.szName, column.flags, flWidth, static_cast<ImGuiID>(column.eColumn));
    }
    ImGui::TableHeadersRow();
    SortIfNeeded();

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_rows.size()));
    while (clipper.Step())
    {
        for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
        {
            const toolkit::SEntryRow& row = m_rows[static_cast<std::size_t>(iRow)];
            ImGui::TableNextRow();
            for (const SColumn& column : COLUMNS)
            {
                if (!ImGui::TableNextColumn())
                {
                    continue;
                }
                if (column.eColumn != EEntryColumn::ID)
                {
                    DrawCell(row, column.eColumn);
                    continue;
                }
                // The ID cell carries the selection over the whole row.
                char szId[16];
                std::snprintf(szId, sizeof(szId), "%08X", row.uId);
                const bool bSelected = m_selected == row.uIndex;
                if (ImGui::Selectable(szId, bSelected, ImGuiSelectableFlags_SpanAllColumns) && !bSelected)
                {
                    m_selected = row.uIndex;
                    const char* szType = formats::BlockTypeName(row.uType);
                    LogDebug("Selected entry {} ({}, '{}', {} bytes)", szId,
                             szType != nullptr ? szType : "unknown type", row.strName, row.uSize);
                }
            }
        }
    }
    ImGui::EndTable();
}

} // namespace amber::explorer
