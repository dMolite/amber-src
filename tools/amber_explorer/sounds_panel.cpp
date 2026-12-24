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
#include "toolkit/files.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>

namespace amber::explorer
{

namespace
{

using toolkit::ESoundColumn;

constexpr const char* ALL_ARCHIVES = "All archives";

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
    // Last, as the saved layout of the table knows the columns by position.
    {"Archive", ESoundColumn::ARCHIVE, ImGuiTableColumnFlags_None, "Ambient00", nullptr},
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

void DrawCell(const toolkit::SSoundRow& row, const toolkit::CSoundCollection& sounds, ESoundColumn eColumn)
{
    switch (eColumn)
    {
        case ESoundColumn::NAME:
            if (row.strName.empty())
            {
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "(no name)");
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
                ImGui::TextColored(ui::palette::RUST_LIGHT, "damaged");
                ImGui::SetItemTooltip("%s", sounds.GetArchive(row.place).vecSoundErrors[row.place.uIndex].c_str());
            }
            break;
        case ESoundColumn::FORMAT:
            if (const auto& sound = sounds.GetSound(row.place))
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
        case ESoundColumn::ARCHIVE:
            ImGui::TextUnformatted(row.strArchive.c_str());
            break;
        case ESoundColumn::ID:
        case ESoundColumn::INDEX:
            break;
    }
}

void LogSelection(const toolkit::SSoundRow& row)
{
    LogDebug("Selected sound {:08X} ('{}', {:.2f} s) of '{}'", row.uId, row.strName, row.dSeconds, row.strArchive);
}

} // namespace

void CSoundsPanel::SetSounds(const toolkit::CSoundCollection* pSounds, const toolkit::SSoundNames* pNames)
{
    if (m_selected && (pSounds == nullptr || !pSounds->Contains(*m_selected)))
    {
        m_selected.reset();
    }
    if (m_shownArchive && (pSounds == nullptr || *m_shownArchive >= pSounds->GetArchives().size()))
    {
        m_shownArchive.reset();
    }
    m_pSounds = pSounds;
    m_rows = pSounds != nullptr ? toolkit::BuildSoundRows(pSounds->GetArchives(), pNames)
                                : std::vector<toolkit::SSoundRow>();
    m_uNamed = static_cast<std::size_t>(std::count_if(m_rows.begin(), m_rows.end(), [](const toolkit::SSoundRow& row)
                                                      { return !row.strName.empty(); }));
    if (!m_rows.empty())
    {
        SortRows();
    }
    m_bFilterDirty = true;
}

SSoundsRequest CSoundsPanel::Draw(const char* szName, bool* pOpen, const SSoundPlayback& playback)
{
    SSoundsRequest request;
    if (ImGui::Begin(szName, pOpen))
    {
        if (m_pSounds == nullptr)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "No audio archive open");
        }
        else
        {
            if (m_bFilterDirty)
            {
                UpdateVisible();
            }
            if (m_visible.size() != m_rows.size())
            {
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu of %zu sounds", m_visible.size(), m_rows.size());
            }
            else
            {
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu sounds, %zu named", m_rows.size(), m_uNamed);
            }
            ImGui::SetItemTooltip("The names come from the levels opened with an audio archive and are kept in "
                                  "soundcache.ae.");
            if (m_uNamed == 0)
            {
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "Open a level (.grf) to name the sounds.");
            }
            if (!playback.bAvailable)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::RUST_LIGHT);
                ImGui::TextWrapped("No sound output found. Connect speakers or headphones, or check the sound settings "
                                   "of the system; the sounds then play without a restart.");
                ImGui::PopStyleColor();
            }
            DrawArchiveChoice();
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
            DrawPlayer(playback, request);
            DrawTable(request);
            // Space starts and stops wherever the keyboard is in the panel,
            // but not while the search takes the keys.
            if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput &&
                ImGui::IsKeyPressed(ImGuiKey_Space, false))
            {
                (playback.sound ? request.bStop : request.bPlay) = true;
            }
        }
    }
    ImGui::End();
    if (request.bPlay && (!m_selected || !playback.bAvailable))
    {
        request.bPlay = false;
    }
    return request;
}

void CSoundsPanel::DrawArchiveChoice()
{
    const std::vector<toolkit::SAudioFile>& vecArchives = m_pSounds->GetArchives();
    if (vecArchives.size() < 2)
    {
        return;
    }
    const std::string strShown = m_shownArchive ? toolkit::GetArchiveName(vecArchives[*m_shownArchive]) : ALL_ARCHIVES;
    ImGui::SetNextItemWidth(-1.0F);
    if (!ImGui::BeginCombo("##archive", strShown.c_str()))
    {
        return;
    }
    if (ImGui::Selectable(ALL_ARCHIVES, !m_shownArchive))
    {
        m_shownArchive.reset();
        m_bFilterDirty = true;
    }
    for (std::size_t uArchive = 0; uArchive < vecArchives.size(); ++uArchive)
    {
        const toolkit::SAudioFile& archive = vecArchives[uArchive];
        // Archives of different folders may have the same name.
        ImGui::PushID(static_cast<int>(uArchive));
        if (ImGui::Selectable(toolkit::GetArchiveName(archive).c_str(), m_shownArchive == uArchive))
        {
            m_shownArchive = uArchive;
            m_bFilterDirty = true;
        }
        ImGui::SetItemTooltip("%s\n%zu sounds", toolkit::PathToUtf8(archive.path).c_str(),
                              archive.archive.vecEntries.size());
        ImGui::PopID();
    }
    ImGui::EndCombo();
}

const formats::SSoundBlock* CSoundsPanel::GetSelectedBlock() const
{
    if (m_pSounds == nullptr || !m_selected)
    {
        return nullptr;
    }
    const std::optional<formats::SSoundBlock>& sound = m_pSounds->GetSound(*m_selected);
    return sound ? &*sound : nullptr;
}

// Play or Stop, and how far the sound has come. A click or drag in the bar
// moves there.
void CSoundsPanel::DrawPlayer(const SSoundPlayback& playback, SSoundsRequest& request)
{
    const float flButtonWidth = ImGui::CalcTextSize("Stop").x + (ImGui::GetStyle().FramePadding.x * 2.0F);
    if (playback.sound)
    {
        request.bStop |= ImGui::Button("Stop", ImVec2(flButtonWidth, 0.0F));
        ImGui::SetItemTooltip("Stop the sound (Space)");
    }
    else
    {
        const bool bPlayable = GetSelectedBlock() != nullptr && playback.bAvailable;
        ImGui::BeginDisabled(!bPlayable);
        request.bPlay |= ImGui::Button("Play", ImVec2(flButtonWidth, 0.0F));
        ImGui::EndDisabled();
        ImGui::SetItemTooltip(playback.bAvailable ? "Play the selected sound (Space, Enter or double click)"
                                                  : "No sound output");
    }
    ImGui::SameLine();
    // Without playback the bar stands for the selected sound, from its start.
    double dLength = playback.dLength;
    if (!playback.sound)
    {
        const formats::SSoundBlock* pSelected = GetSelectedBlock();
        dLength = pSelected != nullptr ? formats::GetSeconds(*pSelected) : 0.0;
    }
    const double dPosition = playback.sound ? playback.dPosition : 0.0;
    const float flFraction = dLength > 0.0 ? static_cast<float>(std::min(dPosition / dLength, 1.0)) : 0.0F;
    char szProgress[64] = "";
    if (playback.sound)
    {
        std::snprintf(szProgress, sizeof(szProgress), "%.2f / %.2f s", dPosition, dLength);
    }
    const ImVec2 barStart = ImGui::GetCursorScreenPos();
    ImGui::ProgressBar(flFraction, ImVec2(-1.0F, 0.0F), szProgress);
    const ImVec2 barSize = ImGui::GetItemRectSize();
    if (dLength <= 0.0 || !playback.bAvailable || barSize.x <= 0.0F)
    {
        return;
    }
    // A button over the bar takes the clicks.
    ImGui::SetCursorScreenPos(barStart);
    ImGui::InvisibleButton("seek", barSize);
    const float flMouseX = std::clamp(ImGui::GetIO().MousePos.x - barStart.x, 0.0F, barSize.x);
    const double dMouseSeconds = dLength * static_cast<double>(flMouseX / barSize.x);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Go to %.2f s", dMouseSeconds);
    }
    if (!ImGui::IsItemActive())
    {
        m_flLastSeekX = -1.0F;
        return;
    }
    if (flMouseX != m_flLastSeekX)
    {
        m_flLastSeekX = flMouseX;
        request.seek = dMouseSeconds;
        request.bPlay |= !playback.sound;
    }
}

void CSoundsPanel::Select(const toolkit::SSoundPlace& place)
{
    const auto found = std::find_if(m_rows.begin(), m_rows.end(),
                                    [&place](const toolkit::SSoundRow& row) { return row.place == place; });
    if (found == m_rows.end())
    {
        return;
    }
    if (m_bFilterDirty)
    {
        UpdateVisible();
    }
    const auto uPosition = static_cast<std::size_t>(found - m_rows.begin());
    if (std::find(m_visible.begin(), m_visible.end(), uPosition) == m_visible.end())
    {
        m_szSearch[0] = '\0';
        m_shownArchive.reset();
        m_bFilterDirty = true;
        LogDebug("Cleared the search to show sound {:08X}", found->uId);
    }
    m_selected = place;
    m_bScrollToSelected = true;
    LogSelection(*found);
}

void CSoundsPanel::UpdateVisible()
{
    const CStopwatch filterTime;
    m_visible = toolkit::FilterSoundRows(m_rows, m_szSearch, m_shownArchive);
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

void CSoundsPanel::DrawTable(SSoundsRequest& request)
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
    std::optional<int> scrollRow;
    if (m_bScrollToSelected)
    {
        for (std::size_t uRow = 0; uRow < m_visible.size(); ++uRow)
        {
            if (m_rows[m_visible[uRow]].place == m_selected)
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
                    DrawCell(row, *m_pSounds, column.eColumn);
                    continue;
                }
                // The ID cell carries the selection over the whole row. The
                // arrow keys, Page Up and Down, Home and End move it. The same
                // ID may stand in several entries, so the row number is its ID.
                char szId[16];
                std::snprintf(szId, sizeof(szId), "%08X", row.uId);
                const bool bSelected = m_selected == row.place;
                if (ImGui::Selectable(szId, bSelected,
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_SelectOnNav |
                                          ImGuiSelectableFlags_AllowDoubleClick))
                {
                    request.bClicked = true;
                    if (!bSelected)
                    {
                        m_selected = row.place;
                        LogSelection(row);
                    }
                    request.bPlay |= ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
                }
                if (bSelected && ImGui::IsItemFocused() &&
                    (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
                {
                    request.bPlay = true;
                }
                if (scrollRow == iRow)
                {
                    ImGui::SetScrollHereY(0.5F);
                }
            }
            ImGui::PopID();
        }
    }
    ImGui::EndTable();
}

} // namespace amber::explorer
