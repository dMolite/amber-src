/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    widgets.hpp
 * Purpose: Small controls that several panels of the explorer share.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <imgui.h>

#include <cstddef>
#include <span>

namespace amber::explorer
{

// The bordered list of categories at the left of a window, as in Options. An
// item names itself with its member szName. Returns true when another item
// was chosen; uSelected then holds it.
template <typename TItem>
bool CategoryList(const char* szId, std::span<const TItem> items, std::size_t& uSelected, const ImVec2& size)
{
    bool bChanged = false;
    if (ImGui::BeginChild(szId, size, ImGuiChildFlags_Borders))
    {
        for (std::size_t i = 0; i < items.size(); ++i)
        {
            if (ImGui::Selectable(items[i].szName, uSelected == i) && uSelected != i)
            {
                uSelected = i;
                bChanged = true;
            }
        }
    }
    ImGui::EndChild();
    return bChanged;
}

// A small button that switches bOn when clicked, for filters. While on it is
// filled and its text has the given color, while off only grey text shows.
// Returns true when it was clicked.
bool ToggleButton(const char* szLabel, bool& bOn, const ImVec4& color);

// Groups of controls in a row, such as a toolbar. A group that would reach
// past the right edge of the window starts a new line, so a narrow window
// shows every control; a group is never split. Each group remembers its width
// from the frame before.
class CToolbarRow
{
public:
    // Starts the next group; szId names it among the groups of the window.
    void BeginGroup(const char* szId);
    void EndGroup();

private:
    ImGuiID m_groupId = 0;
    bool m_bFirst = true;
};

// Two linked rings as high as a line of text, for something that is shared.
// It is an item, so a tooltip can follow.
void LinkIcon(const ImVec4& color);

} // namespace amber::explorer
