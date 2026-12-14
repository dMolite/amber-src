/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    details_view.cpp
 * Purpose: Draws the details of an entry, see details_view.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/details_view.hpp"

#include "core/log.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace amber::ui
{

namespace
{

// A small square of the color, as high as the text. Only shown for now;
// changing the color for tests can come later with a color picker here.
void DrawSwatch(const std::array<std::uint8_t, 3>& color)
{
    constexpr float CHANNEL_MAX = 255.0F;
    const ImVec4 rgba(static_cast<float>(color[0]) / CHANNEL_MAX, static_cast<float>(color[1]) / CHANNEL_MAX,
                      static_cast<float>(color[2]) / CHANNEL_MAX, 1.0F);
    const float flSize = ImGui::GetTextLineHeight();
    ImGui::ColorButton("##color", rgba, ImGuiColorEditFlags_NoAlpha, ImVec2(flSize, flSize));
}

// The table of the fields of a section: label and value. Tables of the same ID
// in a window share the widths of their columns.
bool BeginFields()
{
    constexpr ImGuiTableFlags FIELD_FLAGS = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("fields", 2, FIELD_FLAGS))
    {
        return false;
    }
    ImGui::TableSetupColumn("Field", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
    return true;
}

// The label of a field, muted. With a list it is a tree node that opens it; its
// state is kept by position and label, so the same list of the next block of
// the kind opens the same way. Returns whether the list is open.
bool DrawLabel(const toolkit::SEntryField& field, bool bList)
{
    if (!bList)
    {
        ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", field.strLabel.c_str());
        return false;
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::TEXT_MUTED);
    const bool bOpen = ImGui::TreeNodeEx(field.strLabel.c_str(), ImGuiTreeNodeFlags_NoTreePushOnOpen);
    ImGui::PopStyleColor();
    return bOpen;
}

// The value as text, as a link to an entry or texture, or with a color swatch.
// The subtitle line that is spoken right now stands out.
void DrawValue(const toolkit::SEntryField& field, SDetailsLink& link, std::optional<std::size_t> activeLine,
               ELinks eLinks)
{
    if (field.subtitleLine && field.subtitleLine == activeLine)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::AMBER);
        ImGui::TextWrapped("%s", field.strValue.c_str());
        ImGui::PopStyleColor();
        return;
    }
    // Values link to entries and textures.
    if (eLinks == ELinks::ALL && (field.target || field.texture))
    {
        ImGui::PushStyleColor(ImGuiCol_TextLink, ui::palette::AMBER);
        if (ImGui::TextLink(field.strValue.c_str()))
        {
            link = {field.target, field.texture};
        }
        ImGui::PopStyleColor();
        ImGui::SetItemTooltip(field.target ? "Select this entry" : "Show this texture");
        return;
    }
    if (field.color)
    {
        DrawSwatch(*field.color);
        ImGui::SameLine();
    }
    ImGui::TextWrapped("%s", field.strValue.c_str());
}

// The cells of a row, separated by tabs like TableToText.
std::string RowText(const toolkit::SEntryTable& table, std::size_t uRow)
{
    std::string strText;
    for (std::size_t uColumn = 0; uColumn < table.vecColumns.size(); ++uColumn)
    {
        if (uColumn != 0)
        {
            strText += '	';
        }
        strText += table.GetCell(uRow, uColumn);
    }
    return strText;
}

// Right click on a cell marks it and offers to copy it or its row.
void DrawCellMenu(const toolkit::SEntryTable& table, const SMarkedCell& cell, std::optional<SMarkedCell>& marked)
{
    if (!ImGui::BeginPopupContextItem("cell"))
    {
        return;
    }
    marked = cell;
    if (ImGui::MenuItem("Copy cell", "Ctrl+C"))
    {
        ImGui::SetClipboardText(table.GetCell(cell.uRow, cell.uColumn).c_str());
    }
    if (ImGui::MenuItem("Copy row"))
    {
        ImGui::SetClipboardText(RowText(table, cell.uRow).c_str());
    }
    ImGui::EndPopup();
}

// Right click on a value offers to copy it.
void DrawValueMenu(const toolkit::SEntryField& field)
{
    if (!ImGui::BeginPopupContextItem("value"))
    {
        return;
    }
    if (ImGui::MenuItem("Copy value"))
    {
        ImGui::SetClipboardText(field.strValue.c_str());
    }
    if (ImGui::MenuItem("Copy label and value"))
    {
        ImGui::SetClipboardText((field.strLabel + "	" + field.strValue).c_str());
    }
    ImGui::EndPopup();
}

const char* LinkTooltip(toolkit::ETableLink eLink)
{
    switch (eLink)
    {
        case toolkit::ETableLink::PLACEMENT:
            return "Select this placement; right click to copy";
        case toolkit::ETableLink::SOUND:
            return "Select this sound in the Sounds panel; right click to copy";
        case toolkit::ETableLink::ENTRY:
            break;
    }
    return "Select this entry; right click to copy";
}

// The rows of a list with a Copy button. Only the visible rows are drawn, as a
// model or region may have thousands. A click marks a cell, a link selects its
// entry instead. Returns the block of the link the user clicked, if any.
std::optional<std::uint32_t> DrawList(const toolkit::SEntryTable& table, std::size_t uTable,
                                      std::optional<SMarkedCell>& marked, ELinks eLinks)
{
    const std::size_t uRows = table.GetRowCount();
    if (ImGui::SmallButton("Copy"))
    {
        ImGui::SetClipboardText(toolkit::TableToText(table).c_str());
        LogDebug("Copied the table {} with {} rows", table.strTitle, uRows);
    }
    ImGui::SetItemTooltip("Copy the table as text with tabs, for a spreadsheet. A click marks a cell, which "
                          "Ctrl+C copies; a right click copies a cell or its row.");

    constexpr int MAX_VISIBLE_ROWS = 15;
    const float flRowHeight = ImGui::GetTextLineHeight() + (ImGui::GetStyle().CellPadding.y * 2.0F);
    const int iVisibleRows = static_cast<int>(std::min<std::size_t>(uRows, MAX_VISIBLE_ROWS)) + 1;
    // Room for the header row and a horizontal scrollbar.
    const float flHeight = (flRowHeight * static_cast<float>(iVisibleRows)) + ImGui::GetStyle().ScrollbarSize;
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollX |
                                            ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit |
                                            ImGuiTableFlags_Resizable | ImGuiTableFlags_NoSavedSettings;
    const auto iColumns = static_cast<int>(table.vecColumns.size());
    std::optional<std::uint32_t> clicked;
    if (!ImGui::BeginTable("table", iColumns, TABLE_FLAGS, ImVec2(0.0F, flHeight)))
    {
        return std::nullopt;
    }
    // The number and the header stay in view while scrolling.
    ImGui::TableSetupScrollFreeze(1, 1);
    for (const std::string& strColumn : table.vecColumns)
    {
        ImGui::TableSetupColumn(strColumn.c_str());
    }
    ImGui::TableHeadersRow();

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(uRows));
    while (clipper.Step())
    {
        for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
        {
            const auto uRow = static_cast<std::size_t>(iRow);
            ImGui::TableNextRow();
            for (std::size_t uColumn = 0; uColumn < table.vecColumns.size(); ++uColumn)
            {
                ImGui::TableNextColumn();
                const std::string& strCell = table.GetCell(uRow, uColumn);
                const SMarkedCell cell{uTable, uRow, uColumn};
                const bool bMarked = marked == cell;
                const bool bLink = (eLinks == ELinks::ALL || table.linkKind == toolkit::ETableLink::PLACEMENT) &&
                                   table.linkColumn == uColumn && uRow < table.vecTargets.size() &&
                                   table.vecTargets[uRow].has_value();
                ImGui::PushID(iRow);
                ImGui::PushID(static_cast<int>(uColumn));
                if (bLink)
                {
                    if (bMarked)
                    {
                        ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ImGui::GetColorU32(ImGuiCol_Header));
                    }
                    ImGui::PushStyleColor(ImGuiCol_TextLink, ui::palette::AMBER);
                    if (ImGui::TextLink(strCell.c_str()))
                    {
                        clicked = table.vecTargets[uRow];
                    }
                    ImGui::PopStyleColor();
                    ImGui::SetItemTooltip("%s", LinkTooltip(table.linkKind));
                }
                else if (ImGui::Selectable(strCell.empty() ? " " : strCell.c_str(), bMarked))
                {
                    marked = cell;
                }
                DrawCellMenu(table, cell, marked);
                ImGui::PopID();
                ImGui::PopID();
            }
        }
    }
    ImGui::EndTable();
    return clicked;
}

} // namespace

void CDetailsView::Reset()
{
    m_marked.reset();
}

void CDetailsView::CopyMarkedCell(const toolkit::SEntryDetails& details) const
{
    if (!m_marked || m_marked->uTable >= details.vecTables.size() ||
        !ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) ||
        !ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C))
    {
        return;
    }
    const toolkit::SEntryTable& table = details.vecTables[m_marked->uTable];
    if (m_marked->uRow < table.GetRowCount() && m_marked->uColumn < table.vecColumns.size())
    {
        const std::string& strCell = table.GetCell(m_marked->uRow, m_marked->uColumn);
        ImGui::SetClipboardText(strCell.c_str());
        LogDebug("Copied the cell '{}'", strCell);
    }
}

SDetailsLink CDetailsView::Draw(const toolkit::SEntryDetails& details, std::optional<std::size_t> activeLine,
                                ELinks eLinks)
{
    SDetailsLink link;
    int iSection = 0;
    for (const toolkit::SEntrySection& section : details.vecSections)
    {
        ImGui::SeparatorText(section.strTitle.c_str());
        ImGui::PushID(iSection++);
        bool bFields = BeginFields();
        int iField = 0;
        for (const toolkit::SEntryField& field : section.vecFields)
        {
            const toolkit::SEntryTable* pList =
                field.table && *field.table < details.vecTables.size() ? &details.vecTables[*field.table] : nullptr;
            ImGui::PushID(iField++);
            bool bListOpen = false;
            if (bFields)
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                bListOpen = DrawLabel(field, pList != nullptr);
                ImGui::TableNextColumn();
                DrawValue(field, link, activeLine, eLinks);
                DrawValueMenu(field);
            }
            ImGui::PopID();
            if (!bListOpen)
            {
                continue;
            }
            // The fields go on below the list in a table of the same ID, which
            // keeps the widths of the columns.
            if (bFields)
            {
                ImGui::EndTable();
            }
            ImGui::PushID(field.strLabel.c_str());
            ImGui::Indent();
            if (const std::optional<std::uint32_t> target = DrawList(*pList, *field.table, m_marked, eLinks))
            {
                link = {};
                switch (pList->linkKind)
                {
                    case toolkit::ETableLink::ENTRY:
                        link.entry = target;
                        break;
                    case toolkit::ETableLink::PLACEMENT:
                        link.placement = *target;
                        break;
                    case toolkit::ETableLink::SOUND:
                        link.sound = target;
                        break;
                }
            }
            ImGui::Unindent();
            ImGui::PopID();
            bFields = BeginFields();
        }
        if (bFields)
        {
            ImGui::EndTable();
        }
        ImGui::PopID();
    }
    CopyMarkedCell(details);
    if (!details.strError.empty())
    {
        ImGui::SeparatorText("Content");
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::RUST_LIGHT);
        ImGui::TextWrapped("Not readable: %s", details.strError.c_str());
        ImGui::PopStyleColor();
    }
    if (link.entry)
    {
        LogDebug("Following the link to entry {:08X}", *link.entry);
    }
    if (link.texture)
    {
        LogDebug("Following the link to texture {:08X}", *link.texture);
    }
    if (link.placement)
    {
        LogDebug("Following the link to placement {}", *link.placement);
    }
    if (link.sound)
    {
        LogDebug("Following the link to sound {:08X}", *link.sound);
    }
    return link;
}

} // namespace amber::ui
