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
#include "ui/theme.hpp"
#include "ui/toggle_button.hpp"
#include "widgets.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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
    // Only for scene files.
    {"Resolved name", EEntryColumn::RESOLVED, ImGuiTableColumnFlags_WidthStretch, nullptr},
    {"Kind", EEntryColumn::KIND, ImGuiTableColumnFlags_None, "not understood"},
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
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%08X", row.uType);
            }
            break;
        case EEntryColumn::NAME:
            if (!row.bNamed)
            {
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "(no name)");
            }
            else if (row.strName.empty())
            {
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "(empty name)");
            }
            else
            {
                ImGui::TextUnformatted(row.strName.c_str());
            }
            break;
        case EEntryColumn::RESOLVED:
            if (row.strResolved.empty())
            {
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "-");
            }
            else
            {
                ImGui::TextUnformatted(row.strResolved.c_str());
            }
            break;
        case EEntryColumn::KIND:
            ImGui::TextUnformatted(row.strKind.c_str());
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

void LogSelection(const toolkit::SEntryRow& row)
{
    const char* szType = formats::BlockTypeName(row.uType);
    LogDebug("Selected entry {:08X} ({}, '{}', {} bytes)", row.uId, szType != nullptr ? szType : "unknown type",
             row.strName, row.uSize);
}

} // namespace

void CEntriesPanel::SetContainer(const formats::CContainer* pContainer, std::string strFileName)
{
    m_pContainer = pContainer;
    m_strFileName = std::move(strFileName);
    m_rows = pContainer != nullptr ? toolkit::BuildEntryRows(*pContainer) : std::vector<toolkit::SEntryRow>();
    m_selected.reset();
    m_bScene = false;
    m_strSceneHint.clear();
    m_bLevel = false;
    m_tree.reset();
    m_strLevelHint.clear();
    m_open.clear();
    m_treeVisible.clear();
    m_matches.reset();
    m_scrollNode.reset();
    m_selectedNode.reset();
    m_selectedPlacement.reset();
    // The rows come in directory order; the chosen order applies again before
    // the first filter, so the filter runs only once for a new file.
    if (!m_rows.empty())
    {
        SortRows();
    }
    // Every file has its own types, all shown at first. The search text stays.
    m_typeCounts = toolkit::CountEntryTypes(m_rows);
    m_typeShown.assign(m_typeCounts.size(), true);
    m_bFilterDirty = true;
}

void CEntriesPanel::SetScene(const toolkit::SSceneIndex& scene, std::string strHint)
{
    if (m_pContainer == nullptr)
    {
        return;
    }
    toolkit::AddSceneNames(m_rows, *m_pContainer, scene);
    m_bScene = true;
    m_strSceneHint = std::move(strHint);
    // The order may depend on the new columns.
    SortRows();
}

void CEntriesPanel::SetLevelTree(std::optional<toolkit::SLevelTree> tree, std::string strHint)
{
    if (m_pContainer == nullptr)
    {
        return;
    }
    m_bLevel = true;
    m_tree = std::move(tree);
    m_strLevelHint = std::move(strHint);
    m_open.assign(m_tree ? m_tree->vecNodes.size() : 0, false);
    m_selectedNode.reset();
    m_scrollNode.reset();
    m_bTreeDirty = true;
    m_bMatchesDirty = true;
}

bool CEntriesPanel::Draw(const char* szName, bool* pOpen)
{
    bool bClicked = false;
    if (ImGui::Begin(szName, pOpen))
    {
        if (m_pContainer == nullptr)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "No file open");
        }
        else
        {
            const bool bLevelView = m_bLevel && m_eView == EView::LEVEL;
            if (m_bFilterDirty)
            {
                UpdateVisible();
            }
            if (bLevelView && m_bTreeDirty)
            {
                UpdateTreeVisible();
            }
            if (m_bLevel)
            {
                DrawViewSwitch();
                ImGui::SameLine();
            }
            ImGui::TextUnformatted(m_strFileName.c_str());
            ImGui::SameLine();
            if (bLevelView)
            {
                if (m_matches)
                {
                    ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu hits", m_matches->uHits);
                }
                else
                {
                    ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu rows", m_tree ? m_tree->vecNodes.size() : 0);
                }
            }
            else if (m_visible.size() == m_rows.size())
            {
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu entries", m_rows.size());
            }
            else
            {
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu of %zu entries", m_visible.size(), m_rows.size());
            }
            if (!m_strSceneHint.empty())
            {
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "%s", m_strSceneHint.c_str());
            }
            DrawFilter();
            if (!bLevelView)
            {
                DrawTable(bClicked);
            }
            else if (m_tree)
            {
                DrawTree(*m_tree, bClicked);
            }
            else
            {
                ImGui::TextColored(ui::palette::TEXT_DISABLED, "%s", m_strLevelHint.c_str());
            }
        }
    }
    ImGui::End();
    return bClicked;
}

bool CEntriesPanel::SelectById(std::uint32_t uId)
{
    const auto found =
        std::find_if(m_rows.begin(), m_rows.end(), [uId](const toolkit::SEntryRow& row) { return row.uId == uId; });
    if (found == m_rows.end())
    {
        LogDebug("Entry {:08X} is not in the file", uId);
        return false;
    }
    m_selected = found->uIndex;
    m_selectedPlacement.reset();
    LogSelection(*found);
    if (m_bLevel && m_eView == EView::LEVEL)
    {
        SyncTreeToSelection();
    }
    else
    {
        ShowSelectedRow();
    }
    return true;
}

void CEntriesPanel::ClearSelection()
{
    m_selected.reset();
    m_selectedNode.reset();
    m_selectedPlacement.reset();
}

bool CEntriesPanel::SelectPlacement(std::size_t uPlacement)
{
    if (!m_tree)
    {
        return false;
    }
    const std::optional<std::size_t> node = toolkit::FindPlacementNode(*m_tree, uPlacement);
    if (!node)
    {
        LogDebug("Placement {} is not in the level", uPlacement);
        return false;
    }
    m_eView = EView::LEVEL;
    SelectNode(*m_tree, *node);
    RevealNode(*node);
    UpdateTreeVisible();
    if (std::find(m_treeVisible.begin(), m_treeVisible.end(), *node) == m_treeVisible.end())
    {
        m_szSearch[0] = '\0';
        m_bFilterDirty = true;
        m_bTreeDirty = true;
        m_bMatchesDirty = true;
        LogDebug("Cleared the search to show placement {}", uPlacement);
    }
    return true;
}

void CEntriesPanel::ShowSelectedRow()
{
    if (!m_selected)
    {
        return;
    }
    if (m_bFilterDirty)
    {
        UpdateVisible();
    }
    const auto found = std::find_if(m_visible.begin(), m_visible.end(),
                                    [this](std::size_t uRow) { return m_rows[uRow].uIndex == m_selected; });
    if (found == m_visible.end())
    {
        m_szSearch[0] = '\0';
        m_typeShown.assign(m_typeShown.size(), true);
        m_bFilterDirty = true;
        m_bTreeDirty = true;
        m_bMatchesDirty = true;
        LogDebug("Cleared the filter to show the selected entry");
    }
    m_bScrollToSelected = true;
}

void CEntriesPanel::SyncTreeToSelection()
{
    if (!m_tree || !m_selected || m_pContainer == nullptr)
    {
        return;
    }
    // A placement chosen in the tree stays chosen.
    if (m_selectedPlacement && m_selectedNode)
    {
        RevealNode(*m_selectedNode);
        return;
    }
    const std::uint32_t uId = m_pContainer->GetEntries()[*m_selected].uId;
    if (!m_selectedNode || m_tree->vecNodes[*m_selectedNode].uBlockId != uId)
    {
        m_selectedNode = toolkit::FindBlockNode(*m_tree, uId);
    }
    if (m_selectedNode)
    {
        RevealNode(*m_selectedNode);
    }
}

void CEntriesPanel::RevealNode(std::size_t uNode)
{
    if (!m_tree)
    {
        return;
    }
    const std::vector<toolkit::SLevelNode>& vecNodes = m_tree->vecNodes;
    for (std::size_t uParent = vecNodes[uNode].uParent; uParent != toolkit::NO_PARENT;
         uParent = vecNodes[uParent].uParent)
    {
        m_open[uParent] = true;
    }
    m_scrollNode = uNode;
    m_bTreeDirty = true;
}

// The search box, then one toggle button per block type with its count.
void CEntriesPanel::DrawFilter()
{
    // Ctrl+F jumps into the search box from anywhere.
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_F, ImGuiInputFlags_RouteGlobal))
    {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
    const bool bLevelView = m_bLevel && m_eView == EView::LEVEL;
    const char* szHint = bLevelView ? "Search name, class or block ID (Ctrl+F)"
                         : m_bScene ? "Search name, resolved name, kind, ID or key (Ctrl+F)"
                                    : "Search name, ID or key (Ctrl+F)";
    if (ImGui::InputTextWithHint("##search", szHint, m_szSearch, sizeof(m_szSearch)))
    {
        m_bFilterDirty = true;
        m_bTreeDirty = true;
        m_bMatchesDirty = true;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(m_szSearch[0] == '\0');
    if (ImGui::Button("X", ImVec2(ImGui::GetFrameHeight(), 0.0F)))
    {
        m_szSearch[0] = '\0';
        m_bFilterDirty = true;
        m_bTreeDirty = true;
        m_bMatchesDirty = true;
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Clear the search");
    if (bLevelView)
    {
        return;
    }

    for (std::size_t uIndex = 0; uIndex < m_typeCounts.size(); ++uIndex)
    {
        const toolkit::STypeCount& count = m_typeCounts[uIndex];
        const char* szType = formats::BlockTypeName(count.uType);
        // The part after ### keeps the ID, the type alone names the button.
        const std::string strLabel =
            szType != nullptr ? std::format("{} {}###type{:08X}", szType, count.uCount, count.uType)
                              : std::format("{:08X} {}###type{:08X}", count.uType, count.uCount, count.uType);
        // Wraps into the next line when the panel is narrow.
        if (uIndex > 0)
        {
            const float flNextEnd = ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x +
                                    ImGui::CalcTextSize(strLabel.c_str(), nullptr, true).x +
                                    ImGui::GetStyle().FramePadding.x * 2.0F;
            if (flNextEnd < ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x)
            {
                ImGui::SameLine();
            }
        }
        bool bShown = m_typeShown[uIndex];
        if (ui::ToggleButton(strLabel.c_str(), bShown, ui::palette::TEXT))
        {
            m_typeShown[uIndex] = bShown;
            m_bFilterDirty = true;
        }
        ImGui::SetItemTooltip(bShown ? "Click to hide this type" : "Click to show this type");
    }
}

// Two buttons that switch between the table of blocks and the tree of the
// level.
void CEntriesPanel::DrawViewSwitch()
{
    bool bBlocks = m_eView == EView::BLOCKS;
    if (ui::ToggleButton("Blocks", bBlocks, ui::palette::TEXT))
    {
        if (m_eView != EView::BLOCKS)
        {
            m_eView = EView::BLOCKS;
            ShowSelectedRow();
            LogDebug("Entries show the blocks");
        }
    }
    ImGui::SetItemTooltip("All blocks of the file as a table");
    ImGui::SameLine();
    bool bLevel = m_eView == EView::LEVEL;
    if (ui::ToggleButton("Level", bLevel, ui::palette::TEXT))
    {
        if (m_eView != EView::LEVEL)
        {
            m_eView = EView::LEVEL;
            m_bTreeDirty = true;
            SyncTreeToSelection();
            LogDebug("Entries show the level");
        }
    }
    ImGui::SetItemTooltip("The placements of the level by class, with property set and object");
}

// Builds the list of shown tree rows again after a branch opened or closed or
// the search changed. A search shows the paths to its hits.
void CEntriesPanel::UpdateTreeVisible()
{
    m_bTreeDirty = false;
    m_treeVisible.clear();
    if (!m_tree)
    {
        return;
    }
    if (m_bMatchesDirty)
    {
        m_bMatchesDirty = false;
        const bool bWasSearching = m_matches.has_value();
        m_matches.reset();
        if (m_szSearch[0] != '\0')
        {
            const CStopwatch matchTime;
            m_matches = toolkit::MatchLevelTree(*m_tree, m_szSearch);
            LogDebug("Level search '{}': {} hits of {} rows in {:.1f} ms", m_szSearch, m_matches->uHits,
                     m_tree->vecNodes.size(), matchTime.GetMilliseconds());
        }
        else if (bWasSearching && m_selectedNode)
        {
            // The row chosen during the search stays in view.
            RevealNode(*m_selectedNode);
        }
    }
    m_treeVisible = toolkit::VisibleLevelRows(*m_tree, m_open, m_matches ? &*m_matches : nullptr);
}

bool CEntriesPanel::SelectNode(const toolkit::SLevelTree& tree, std::size_t uNode)
{
    const toolkit::SLevelNode& node = tree.vecNodes[uNode];
    m_selectedNode = uNode;
    // A property set shows the placement it belongs to.
    m_selectedPlacement.reset();
    if (node.kind == toolkit::ELevelNode::PLACEMENT)
    {
        m_selectedPlacement = node.uIndex;
    }
    else if (node.kind == toolkit::ELevelNode::PROPERTIES)
    {
        m_selectedPlacement = tree.vecNodes[node.uParent].uIndex;
    }
    if (node.uBlockId == 0)
    {
        return false;
    }
    const auto found = std::find_if(m_rows.begin(), m_rows.end(),
                                    [&node](const toolkit::SEntryRow& row) { return row.uId == node.uBlockId; });
    if (found == m_rows.end())
    {
        LogDebug("Block {:08X} of '{}' is not in the file", node.uBlockId, node.strLabel);
        return false;
    }
    m_selected = found->uIndex;
    LogDebug("Selected {} '{}'", toolkit::LevelNodeKindName(node.kind), node.strLabel);
    LogSelection(*found);
    return true;
}

void CEntriesPanel::DrawTree(const toolkit::SLevelTree& tree, bool& bClicked)
{
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                            ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable |
                                            ImGuiTableFlags_SizingFixedFit;
    if (!ImGui::BeginTable("level", 3, TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_NoHide);
    ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_None, ImGui::CalcTextSize("properties").x);
    ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_None, ImGui::CalcTextSize("00000000").x);
    ImGui::TableHeadersRow();

    const std::vector<toolkit::SLevelNode>& vecNodes = tree.vecNodes;
    const float flIndent = ImGui::GetStyle().IndentSpacing;
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_treeVisible.size()));
    // The row to scroll to must be drawn even while it is outside the view.
    std::optional<int> scrollRow;
    if (m_scrollNode)
    {
        const auto found = std::find(m_treeVisible.begin(), m_treeVisible.end(), *m_scrollNode);
        if (found != m_treeVisible.end())
        {
            scrollRow = static_cast<int>(found - m_treeVisible.begin());
            clipper.IncludeItemByIndex(*scrollRow);
        }
        m_scrollNode.reset();
    }
    while (clipper.Step())
    {
        for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
        {
            const std::size_t uNode = m_treeVisible[static_cast<std::size_t>(iRow)];
            const toolkit::SLevelNode& node = vecNodes[uNode];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::PushID(static_cast<int>(uNode));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (static_cast<float>(node.uDepth) * flIndent));
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_OpenOnArrow |
                                       ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_NoTreePushOnOpen;
            if (node.uEnd == uNode + 1)
            {
                flags |= ImGuiTreeNodeFlags_Leaf;
            }
            if (m_selectedNode == uNode)
            {
                flags |= ImGuiTreeNodeFlags_Selected;
            }
            // A branch is open when the next row lies in it; a search opens the
            // paths to its hits by itself.
            const auto uRow = static_cast<std::size_t>(iRow);
            const bool bExpanded =
                uRow + 1 < m_treeVisible.size() && vecNodes[m_treeVisible[uRow + 1]].uParent == uNode;
            const bool bOnPath = m_matches && m_matches->vecOnPath[uNode];
            const bool bHit = m_matches && m_matches->vecHit[uNode];
            ImGui::SetNextItemOpen(bExpanded);
            const std::string strLabel = node.kind == toolkit::ELevelNode::CLASS
                                             ? std::format("{} ({})", node.strLabel, node.uIndex)
                                             : node.strLabel;
            if (bHit)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::AMBER);
            }
            const bool bOpen = ImGui::TreeNodeEx("node", flags, "%s", strLabel.c_str());
            if (bHit)
            {
                ImGui::PopStyleColor();
            }
            if (ImGui::IsItemToggledOpen())
            {
                if (!bOnPath)
                {
                    m_open[uNode] = bOpen;
                    m_bTreeDirty = true;
                }
            }
            else if (ImGui::IsItemClicked() && m_selectedNode != uNode)
            {
                bClicked = SelectNode(tree, uNode) || bClicked;
            }
            if (m_selectedNode == uNode && m_selectedPlacement && ImGui::IsItemHovered() &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            {
                m_bFlyRequested = true;
            }
            if (scrollRow == iRow)
            {
                ImGui::SetScrollHereY(0.5F);
            }
            if (node.uUses > 1)
            {
                ImGui::SameLine();
                LinkIcon(ui::palette::BRASS);
                ImGui::SetItemTooltip("Shown by %zu placements", node.uUses);
            }
            if (!node.strError.empty())
            {
                ImGui::SameLine();
                ImGui::TextColored(ui::palette::RUST_LIGHT, "(cannot read)");
                ImGui::SetItemTooltip("%s", node.strError.c_str());
            }
            ImGui::PopID();

            ImGui::TableNextColumn();
            const std::string_view strKind = toolkit::LevelNodeKindName(node.kind);
            ImGui::TextColored(ui::palette::TEXT_MUTED, "%.*s", static_cast<int>(strKind.size()), strKind.data());
            ImGui::TableNextColumn();
            if (node.uBlockId != 0)
            {
                ImGui::Text("%08X", node.uBlockId);
            }
        }
    }
    ImGui::EndTable();
}

// Builds the list of shown rows again after a change of filter or order.
void CEntriesPanel::UpdateVisible()
{
    toolkit::SEntryFilter filter;
    filter.strText = m_szSearch;
    std::size_t uShownTypes = 0;
    for (std::size_t uIndex = 0; uIndex < m_typeCounts.size(); ++uIndex)
    {
        if (m_typeShown[uIndex])
        {
            filter.vecTypes.push_back(m_typeCounts[uIndex].uType);
            ++uShownTypes;
        }
    }
    // All types shown is the same as no type filter; none shown, no rows.
    if (uShownTypes == m_typeCounts.size())
    {
        filter.vecTypes.clear();
    }
    const CStopwatch filterTime;
    if (uShownTypes == 0 && !m_typeCounts.empty())
    {
        m_visible.clear();
    }
    else
    {
        m_visible = toolkit::FilterEntryRows(m_rows, filter);
    }
    m_bFilterDirty = false;
    LogDebug("Filter '{}', {} of {} types: {} of {} entries in {:.1f} ms", filter.strText, uShownTypes,
             m_typeCounts.size(), m_visible.size(), m_rows.size(), filterTime.GetMilliseconds());
}

// Sorts when the user picked another column or direction in the header.
void CEntriesPanel::SortIfNeeded()
{
    ImGuiTableSortSpecs* pSpecs = ImGui::TableGetSortSpecs();
    if (pSpecs == nullptr || !pSpecs->SpecsDirty || pSpecs->SpecsCount == 0)
    {
        return;
    }
    pSpecs->SpecsDirty = false;
    const ImGuiTableColumnSortSpecs& spec = pSpecs->Specs[0];
    const auto eColumn = static_cast<EEntryColumn>(spec.ColumnUserID);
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

void CEntriesPanel::SortRows()
{
    const CStopwatch sortTime;
    toolkit::SortEntryRows(m_rows, m_eSortColumn, m_bSortAscending);
    LogDebug("Sorted {} entries by {}, {}, in {:.1f} ms", m_rows.size(), ColumnName(m_eSortColumn),
             m_bSortAscending ? "ascending" : "descending", sortTime.GetMilliseconds());
    // The shown rows are positions in m_rows, which changed.
    m_bFilterDirty = true;
}

void CEntriesPanel::DrawTable(bool& bClicked)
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
        const bool bSceneColumn = column.eColumn == EEntryColumn::RESOLVED || column.eColumn == EEntryColumn::KIND;
        const ImGuiTableColumnFlags flags =
            column.flags | (bSceneColumn && !m_bScene ? ImGuiTableColumnFlags_Disabled : ImGuiTableColumnFlags_None);
        ImGui::TableSetupColumn(column.szName, flags, flWidth, static_cast<ImGuiID>(column.eColumn));
    }
    ImGui::TableHeadersRow();
    SortIfNeeded();
    if (m_bFilterDirty)
    {
        UpdateVisible();
    }

    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(m_visible.size()));
    // The row to scroll to must be drawn even while it is outside the view.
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
            const toolkit::SEntryRow& row = m_rows[m_visible[static_cast<std::size_t>(iRow)]];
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
                // The ID cell carries the selection over the whole row. The
                // arrow keys, Page Up and Down, Home and End move it.
                char szId[16];
                std::snprintf(szId, sizeof(szId), "%08X", row.uId);
                const bool bSelected = m_selected == row.uIndex;
                if (ImGui::Selectable(szId, bSelected,
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_SelectOnNav))
                {
                    bClicked = true;
                    m_selectedPlacement.reset();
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
