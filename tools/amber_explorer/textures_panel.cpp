/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    textures_panel.cpp
 * Purpose: The Textures panel of the explorer, see textures_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "textures_panel.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "theme.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <utility>

namespace amber::explorer
{

namespace
{

using toolkit::ETextureColumn;

// The column ID that Dear ImGui reports for sorting is the ETextureColumn.
struct SColumn
{
    const char* szName;
    ETextureColumn eColumn;
    ImGuiTableColumnFlags flags;
    // Text that sets the first width; nullptr for the column that takes the rest.
    const char* szWidthSample;
};

constexpr SColumn COLUMNS[] = {
    // The ID column holds the selection, so it cannot be hidden.
    {"ID", ETextureColumn::ID, ImGuiTableColumnFlags_NoHide, "00000000"},
    {"Name", ETextureColumn::NAME, ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_DefaultSort, nullptr},
    {"Size", ETextureColumn::SIZE, ImGuiTableColumnFlags_None, "000 x 000"},
    {"Format", ETextureColumn::BITS, ImGuiTableColumnFlags_None, "8 bit palette"},
};

const char* ColumnName(ETextureColumn eColumn)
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

void DrawCell(const toolkit::STextureRow& row, ETextureColumn eColumn)
{
    switch (eColumn)
    {
        case ETextureColumn::NAME:
            if (row.strName.empty())
            {
                ImGui::TextColored(palette::TEXT_DISABLED, "(no name)");
            }
            else
            {
                ImGui::TextUnformatted(row.strName.c_str());
            }
            break;
        case ETextureColumn::SIZE:
            ImGui::Text("%u x %u", row.uWidth, row.uHeight);
            break;
        case ETextureColumn::BITS:
            ImGui::Text(row.bPalette ? "%u bit palette" : "%u bit", row.uBitsPerTexel);
            break;
        case ETextureColumn::ID:
        case ETextureColumn::INDEX:
            break;
    }
}

void LogSelection(const toolkit::STextureRow& row)
{
    LogDebug("Selected texture {:08X} ('{}', {} x {}, {} bit)", row.uId, row.strName, row.uWidth, row.uHeight,
             row.uBitsPerTexel);
}

} // namespace

void CTexturesPanel::SetTextures(const toolkit::SLevelTextures* pTextures, std::string strReason)
{
    m_pTextures = pTextures;
    m_strReason = std::move(strReason);
    m_rows = pTextures != nullptr ? toolkit::BuildTextureRows(pTextures->list) : std::vector<toolkit::STextureRow>();
    m_selected.reset();
    if (!m_rows.empty())
    {
        SortRows();
    }
    m_bFilterDirty = true;
}

bool CTexturesPanel::Draw(const char* szName, bool* pOpen)
{
    bool bClicked = false;
    if (ImGui::Begin(szName, pOpen))
    {
        if (m_pTextures == nullptr)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "%s", m_strReason.empty() ? "No file open" : m_strReason.c_str());
        }
        else
        {
            if (m_bFilterDirty)
            {
                UpdateVisible();
            }
            if (m_visible.size() == m_rows.size())
            {
                ImGui::TextColored(palette::TEXT_MUTED, "%zu textures, %zu named", m_rows.size(),
                                   m_pTextures->list.uNamed);
            }
            else
            {
                ImGui::TextColored(palette::TEXT_MUTED, "%zu of %zu textures", m_visible.size(), m_rows.size());
            }
            if (!m_pTextures->finder)
            {
                ImGui::TextColored(palette::RUST_LIGHT, "The textures cannot be matched to the materials");
            }
            ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
            if (ImGui::InputTextWithHint("##search", "Search name or ID", m_szSearch, sizeof(m_szSearch)))
            {
                m_bFilterDirty = true;
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(m_szSearch[0] == '\0');
            if (ImGui::Button("X", ImVec2(ImGui::GetFrameHeight(), 0.0F)))
            {
                m_szSearch[0] = '\0';
                m_bFilterDirty = true;
            }
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("Clear the search");
            DrawTable(bClicked);
        }
    }
    ImGui::End();
    return bClicked;
}

bool CTexturesPanel::SelectById(std::uint32_t uTextureId)
{
    const auto found = std::find_if(m_rows.begin(), m_rows.end(),
                                    [uTextureId](const toolkit::STextureRow& row) { return row.uId == uTextureId; });
    if (found == m_rows.end())
    {
        LogDebug("Texture {:08X} is not in the texture files", uTextureId);
        return false;
    }
    if (m_bFilterDirty)
    {
        UpdateVisible();
    }
    const auto uPosition = static_cast<std::size_t>(found - m_rows.begin());
    if (std::find(m_visible.begin(), m_visible.end(), uPosition) == m_visible.end())
    {
        m_szSearch[0] = '\0';
        m_bFilterDirty = true;
        LogDebug("Cleared the search to show texture {:08X}", uTextureId);
    }
    m_selected = found->uIndex;
    m_bScrollToSelected = true;
    LogSelection(*found);
    return true;
}

void CTexturesPanel::UpdateVisible()
{
    const CStopwatch filterTime;
    m_visible = toolkit::FilterTextureRows(m_rows, m_szSearch);
    m_bFilterDirty = false;
    LogDebug("Texture search '{}': {} of {} textures in {:.1f} ms", m_szSearch, m_visible.size(), m_rows.size(),
             filterTime.GetMilliseconds());
}

void CTexturesPanel::SortIfNeeded()
{
    ImGuiTableSortSpecs* pSpecs = ImGui::TableGetSortSpecs();
    if (pSpecs == nullptr || !pSpecs->SpecsDirty || pSpecs->SpecsCount == 0)
    {
        return;
    }
    pSpecs->SpecsDirty = false;
    const ImGuiTableColumnSortSpecs& spec = pSpecs->Specs[0];
    const auto eColumn = static_cast<ETextureColumn>(spec.ColumnUserID);
    const bool bAscending = spec.SortDirection != ImGuiSortDirection_Descending;
    // The first frame reports the saved order, which the rows may have already.
    if (eColumn == m_eSortColumn && bAscending == m_bSortAscending)
    {
        return;
    }
    m_eSortColumn = eColumn;
    m_bSortAscending = bAscending;
    SortRows();
}

void CTexturesPanel::SortRows()
{
    const CStopwatch sortTime;
    toolkit::SortTextureRows(m_rows, m_eSortColumn, m_bSortAscending);
    LogDebug("Sorted {} textures by {}, {}, in {:.1f} ms", m_rows.size(), ColumnName(m_eSortColumn),
             m_bSortAscending ? "ascending" : "descending", sortTime.GetMilliseconds());
    m_bFilterDirty = true;
}

void CTexturesPanel::DrawTable(bool& bClicked)
{
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                            ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable |
                                            ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable |
                                            ImGuiTableFlags_Sortable | ImGuiTableFlags_SizingFixedFit;
    if (!ImGui::BeginTable("textures", static_cast<int>(std::size(COLUMNS)), TABLE_FLAGS))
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
    if (m_bFilterDirty)
    {
        UpdateVisible();
    }

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_visible.size()));
    std::optional<int> scrollRow;
    if (m_bScrollToSelected)
    {
        for (std::size_t uRow = 0; uRow < m_visible.size(); ++uRow)
        {
            if (m_rows[m_visible[uRow]].uIndex == m_selected)
            {
                scrollRow = static_cast<int>(uRow);
                clipper.IncludeItemByIndex(*scrollRow);
                break;
            }
        }
        m_bScrollToSelected = false;
    }
    while (clipper.Step())
    {
        for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
        {
            const toolkit::STextureRow& row = m_rows[m_visible[static_cast<std::size_t>(iRow)]];
            ImGui::TableNextRow();
            for (const SColumn& column : COLUMNS)
            {
                if (!ImGui::TableNextColumn())
                {
                    continue;
                }
                if (column.eColumn != ETextureColumn::ID)
                {
                    DrawCell(row, column.eColumn);
                    continue;
                }
                // The ID cell carries the selection over the whole row.
                char szId[16];
                std::snprintf(szId, sizeof(szId), "%08X", row.uId);
                const bool bSelected = m_selected == row.uIndex;
                if (ImGui::Selectable(szId, bSelected, ImGuiSelectableFlags_SpanAllColumns))
                {
                    bClicked = true;
                    if (!bSelected)
                    {
                        m_selected = row.uIndex;
                        LogSelection(row);
                    }
                }
                if (scrollRow == iRow)
                {
                    ImGui::SetScrollHereY(0.5F);
                }
            }
        }
    }
    ImGui::EndTable();
}

} // namespace amber::explorer
