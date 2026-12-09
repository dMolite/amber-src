/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sounds_panel.cpp
 * Purpose: The Sounds panel of the explorer, see sounds_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "sounds_panel.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "theme.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace amber::explorer
{

namespace
{

using toolkit::ESoundColumn;

// The column ID that Dear ImGui reports for sorting is the ESoundColumn.
struct SColumn
{
    const char* szName;
    ESoundColumn eColumn;
    ImGuiTableColumnFlags flags;
    // Text that sets the first width; nullptr for the column that takes the rest.
    const char* szWidthSample;
    const char* szTooltip;
};

constexpr SColumn COLUMNS[] = {
    // The ID column holds the selection, so it cannot be hidden.
    {"ID", ESoundColumn::ID, ImGuiTableColumnFlags_NoHide, "00000000", nullptr},
    {"Name", ESoundColumn::NAME, ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_DefaultSort, nullptr,
     nullptr},
    {"Length", ESoundColumn::LENGTH, ImGuiTableColumnFlags_PreferSortDescending, "000.00 s", nullptr},
    {"Format", ESoundColumn::FORMAT, ImGuiTableColumnFlags_DefaultHide, "44100 Hz stereo 16 bit ADPCM", nullptr},
    {"Lines", ESoundColumn::LINES, ImGuiTableColumnFlags_PreferSortDescending, "Lines", "Subtitle lines"},
    {"Uses", ESoundColumn::USES, ImGuiTableColumnFlags_PreferSortDescending, "Uses",
     "Properties of the levels in the same folder that name the sound"},
};

const char* ColumnName(ESoundColumn eColumn)
{
    for (const SColumn& column : COLUMNS)
    {
        if (column.eColumn == eColumn)
        {
            return column.szName;
        }
    }
    return "position";
}

// Counts of 0 stay empty, so that the others stand out.
void DrawCount(std::size_t uCount)
{
    if (uCount != 0)
    {
        ImGui::Text("%zu", uCount);
    }
}

void DrawCell(const toolkit::SSoundRow& row, const toolkit::SAudioFile& audio, ESoundColumn eColumn)
{
    switch (eColumn)
    {
        case ESoundColumn::NAME:
            if (row.strName.empty())
            {
                ImGui::TextColored(palette::TEXT_DISABLED, "(no name)");
            }
            else
            {
                ImGui::TextUnformatted(row.strName.c_str());
            }
            break;
        case ESoundColumn::LENGTH:
            if (row.bReadable)
            {
                ImGui::Text("%.2f s", row.dSeconds);
            }
            else
            {
                ImGui::TextColored(palette::RUST_LIGHT, "damaged");
                ImGui::SetItemTooltip("%s", audio.vecSoundErrors[row.uIndex].c_str());
            }
            break;
        case ESoundColumn::FORMAT:
            if (const auto& sound = audio.vecSounds[row.uIndex])
            {
                ImGui::TextUnformatted(toolkit::DescribeSoundFormat(*sound).c_str());
            }
            break;
        case ESoundColumn::LINES:
            DrawCount(row.uLines);
            break;
        case ESoundColumn::USES:
            DrawCount(row.uUses);
            break;
        case ESoundColumn::ID:
        case ESoundColumn::INDEX:
            break;
    }
}

void LogSelection(const toolkit::SSoundRow& row)
{
    LogDebug("Selected sound {:08X} ('{}', {:.2f} s)", row.uId, row.strName, row.dSeconds);
}

} // namespace

void CSoundsPanel::SetAudio(const toolkit::SAudioFile* pAudio, const toolkit::SSoundNames* pNames, bool bReadingNames)
{
    if (pAudio != m_pAudio)
    {
        m_selected.reset();
    }
    m_pAudio = pAudio;
    m_bReadingNames = bReadingNames;
    m_rows = pAudio != nullptr ? toolkit::BuildSoundRows(*pAudio, pNames) : std::vector<toolkit::SSoundRow>();
    m_uNamed = static_cast<std::size_t>(std::count_if(m_rows.begin(), m_rows.end(), [](const toolkit::SSoundRow& row)
                                                      { return !row.strName.empty(); }));
    if (!m_rows.empty())
    {
        SortRows();
    }
    m_bFilterDirty = true;
}

bool CSoundsPanel::Draw(const char* szName, bool* pOpen)
{
    bool bClicked = false;
    if (ImGui::Begin(szName, pOpen))
    {
        if (m_pAudio == nullptr)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "No audio archive open");
        }
        else
        {
            if (m_bFilterDirty)
            {
                UpdateVisible();
            }
            if (m_visible.size() != m_rows.size())
            {
                ImGui::TextColored(palette::TEXT_MUTED, "%zu of %zu sounds", m_visible.size(), m_rows.size());
            }
            else if (m_bReadingNames)
            {
                ImGui::TextColored(palette::TEXT_MUTED, "%zu sounds, reading the names from the levels...",
                                   m_rows.size());
            }
            else
            {
                ImGui::TextColored(palette::TEXT_MUTED, "%zu sounds, %zu named", m_rows.size(), m_uNamed);
            }
            ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
            if (ImGui::InputTextWithHint("##search", "Search name, ID or subtitles", m_szSearch, sizeof(m_szSearch)))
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

void CSoundsPanel::UpdateVisible()
{
    const CStopwatch filterTime;
    m_visible = toolkit::FilterSoundRows(m_rows, m_szSearch);
    m_bFilterDirty = false;
    LogDebug("Sound search '{}': {} of {} sounds in {:.1f} ms", m_szSearch, m_visible.size(), m_rows.size(),
             filterTime.GetMilliseconds());
}

void CSoundsPanel::SortIfNeeded()
{
    ImGuiTableSortSpecs* pSpecs = ImGui::TableGetSortSpecs();
    if (pSpecs == nullptr || !pSpecs->SpecsDirty || pSpecs->SpecsCount == 0)
    {
        return;
    }
    pSpecs->SpecsDirty = false;
    const ImGuiTableColumnSortSpecs& spec = pSpecs->Specs[0];
    const auto eColumn = static_cast<ESoundColumn>(spec.ColumnUserID);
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

void CSoundsPanel::SortRows()
{
    const CStopwatch sortTime;
    toolkit::SortSoundRows(m_rows, m_eSortColumn, m_bSortAscending);
    LogDebug("Sorted {} sounds by {}, {}, in {:.1f} ms", m_rows.size(), ColumnName(m_eSortColumn),
             m_bSortAscending ? "ascending" : "descending", sortTime.GetMilliseconds());
    m_bFilterDirty = true;
}

void CSoundsPanel::DrawTable(bool& bClicked)
{
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                            ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable |
                                            ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable |
                                            ImGuiTableFlags_Sortable | ImGuiTableFlags_SizingFixedFit;
    if (!ImGui::BeginTable("sounds", static_cast<int>(std::size(COLUMNS)), TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    for (const SColumn& column : COLUMNS)
    {
        const float flWidth = column.szWidthSample != nullptr ? ImGui::CalcTextSize(column.szWidthSample).x : 0.0F;
        ImGui::TableSetupColumn(column.szName, column.flags, flWidth, static_cast<ImGuiID>(column.eColumn));
    }
    // The header row by hand, so that columns can explain themselves.
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    for (int iColumn = 0; iColumn < static_cast<int>(std::size(COLUMNS)); ++iColumn)
    {
        if (!ImGui::TableSetColumnIndex(iColumn))
        {
            continue;
        }
        const SColumn& column = COLUMNS[iColumn];
        ImGui::TableHeader(column.szName);
        if (column.szTooltip != nullptr)
        {
            ImGui::SetItemTooltip("%s", column.szTooltip);
        }
    }
    SortIfNeeded();
    if (m_bFilterDirty)
    {
        UpdateVisible();
    }

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_visible.size()));
    while (clipper.Step())
    {
        for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
        {
            const toolkit::SSoundRow& row = m_rows[m_visible[static_cast<std::size_t>(iRow)]];
            ImGui::TableNextRow();
            ImGui::PushID(iRow);
            for (const SColumn& column : COLUMNS)
            {
                if (!ImGui::TableNextColumn())
                {
                    continue;
                }
                if (column.eColumn != ESoundColumn::ID)
                {
                    DrawCell(row, *m_pAudio, column.eColumn);
                    continue;
                }
                // The ID cell carries the selection over the whole row. The
                // arrow keys, Page Up and Down, Home and End move it. The same
                // ID may stand in several entries, so the row number is its ID.
                char szId[16];
                std::snprintf(szId, sizeof(szId), "%08X", row.uId);
                const bool bSelected = m_selected == row.uIndex;
                if (ImGui::Selectable(szId, bSelected,
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_SelectOnNav))
                {
                    bClicked = true;
                    if (!bSelected)
                    {
                        m_selected = row.uIndex;
                        LogSelection(row);
                    }
                }
            }
            ImGui::PopID();
        }
    }
    ImGui::EndTable();
}

} // namespace amber::explorer
