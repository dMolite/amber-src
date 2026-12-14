/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hex_panel.cpp
 * Purpose: The Hex panel of the explorer, see hex_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "hex_panel.hpp"

#include "core/log.hpp"
#include "toolkit/hex_dump.hpp"
#include "ui/theme.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace amber::explorer
{

void CHexPanel::Draw(const char* szName, bool* pOpen, const formats::CContainer* pContainer,
                     std::optional<std::size_t> selected)
{
    if (ImGui::Begin(szName, pOpen))
    {
        if (pContainer == nullptr)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "No file open");
        }
        else if (!selected || *selected >= pContainer->GetEntries().size())
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "Select an entry in the Entries panel");
        }
        else
        {
            DrawEntry(*pContainer, *selected);
        }
    }
    ImGui::End();
}

// A line about the entry with the Copy button, then the dump.
void CHexPanel::DrawEntry(const formats::CContainer& container, std::size_t uSelected)
{
    const formats::SContainerEntry& entry = container.GetEntries()[uSelected];
    const std::span<const std::uint8_t> data = container.GetData(entry);
    const bool bChanged = &container != m_pShownContainer || uSelected != m_shown;
    if (bChanged)
    {
        m_pShownContainer = &container;
        m_shown = uSelected;
        LogDebug("Hex view shows entry {:08X}, {} bytes", entry.uId, data.size());
    }

    ImGui::Text("%08X", entry.uId);
    ImGui::SameLine();
    const char* szType = formats::BlockTypeName(entry.uType);
    ImGui::TextUnformatted(szType != nullptr ? szType : "unknown type");
    if (const std::string* pName = container.FindName(entry.uKey))
    {
        ImGui::SameLine();
        ImGui::TextUnformatted(pName->c_str());
    }
    ImGui::SameLine();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu bytes", data.size());
    ImGui::SameLine();
    ImGui::BeginDisabled(data.empty());
    if (ImGui::SmallButton("Copy"))
    {
        ImGui::SetClipboardText(toolkit::FormatHexDump(data).c_str());
        LogDebug("Copied the hex dump of entry {:08X}, {} bytes", entry.uId, data.size());
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Copies the whole dump as text");
    ImGui::Separator();

    if (data.empty())
    {
        ImGui::TextColored(ui::palette::TEXT_MUTED, "The entry holds no bytes");
        return;
    }
    // Another entry starts at the top.
    if (bChanged)
    {
        ImGui::SetNextWindowScroll(ImVec2(0.0F, 0.0F));
    }
    if (ImGui::BeginChild("dump", ImVec2(0.0F, 0.0F), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
    {
        ImGui::PushFont(m_pFont, 0.0F);
        const float flGap = ImGui::CalcTextSize("  ").x;
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(toolkit::HexLineCount(data.size())));
        while (clipper.Step())
        {
            for (int iLine = clipper.DisplayStart; iLine < clipper.DisplayEnd; ++iLine)
            {
                const toolkit::SHexLine line = toolkit::FormatHexLine(data, static_cast<std::size_t>(iLine));
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", line.strOffset.c_str());
                ImGui::SameLine(0.0F, flGap);
                ImGui::TextUnformatted(line.strHex.c_str());
                ImGui::SameLine(0.0F, flGap);
                ImGui::TextColored(ui::palette::AMBER, "%s", line.strText.c_str());
            }
        }
        ImGui::PopFont();
    }
    ImGui::EndChild();
}

} // namespace amber::explorer
