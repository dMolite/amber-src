/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    properties_panel.cpp
 * Purpose: The Properties panel of the explorer, see properties_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "properties_panel.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "theme.hpp"

#include <imgui.h>

#include <array>
#include <cstdint>
#include <string>

namespace amber::explorer
{

namespace
{

// A small square of the colour, as high as the text. Only shown for now;
// changing the colour for tests can come later with a colour picker here.
void DrawSwatch(const std::array<std::uint8_t, 3>& colour)
{
    constexpr float CHANNEL_MAX = 255.0F;
    const ImVec4 rgba(static_cast<float>(colour[0]) / CHANNEL_MAX, static_cast<float>(colour[1]) / CHANNEL_MAX,
                      static_cast<float>(colour[2]) / CHANNEL_MAX, 1.0F);
    const float flSize = ImGui::GetTextLineHeight();
    ImGui::ColorButton("##colour", rgba, ImGuiColorEditFlags_NoAlpha, ImVec2(flSize, flSize));
}

} // namespace

void CPropertiesPanel::SetContainer(const formats::CContainer* pContainer)
{
    m_pContainer = pContainer;
    m_shown.reset();
    m_details = {};
    m_references.reset();
    if (pContainer != nullptr)
    {
        const CStopwatch indexTime;
        m_references.emplace(*pContainer);
        LogDebug("Reference index built in {:.1f} ms", indexTime.GetMilliseconds());
    }
}

std::optional<std::uint32_t> CPropertiesPanel::Draw(const char* szName, bool* pOpen,
                                                    std::optional<std::size_t> selected)
{
    std::optional<std::uint32_t> target;
    if (ImGui::Begin(szName, pOpen))
    {
        if (m_pContainer == nullptr || !m_references)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "No file open");
        }
        else if (!selected || *selected >= m_pContainer->GetEntries().size())
        {
            ImGui::TextColored(palette::TEXT_MUTED, "No entry selected");
        }
        else
        {
            if (selected != m_shown)
            {
                const formats::SContainerEntry& entry = m_pContainer->GetEntries()[*selected];
                m_details = toolkit::DescribeEntry(*m_pContainer, entry, *m_references);
                m_shown = selected;
                LogDebug("Properties of entry {:08X}: {} sections{}", entry.uId, m_details.vecSections.size(),
                         m_details.strError.empty() ? "" : ", content not readable");
            }
            target = DrawDetails();
        }
    }
    ImGui::End();
    return target;
}

// One table per section: the label muted, the value as text or as a link.
std::optional<std::uint32_t> CPropertiesPanel::DrawDetails()
{
    std::optional<std::uint32_t> target;
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings;
    int iSection = 0;
    for (const toolkit::SEntrySection& section : m_details.vecSections)
    {
        ImGui::SeparatorText(section.strTitle.c_str());
        ImGui::PushID(iSection++);
        if (ImGui::BeginTable("fields", 2, TABLE_FLAGS))
        {
            ImGui::TableSetupColumn("Field", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
            int iField = 0;
            for (const toolkit::SEntryField& field : section.vecFields)
            {
                ImGui::PushID(iField++);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextColored(palette::TEXT_MUTED, "%s", field.strLabel.c_str());
                ImGui::TableNextColumn();
                if (field.target)
                {
                    ImGui::PushStyleColor(ImGuiCol_TextLink, palette::AMBER);
                    if (ImGui::TextLink(field.strValue.c_str()))
                    {
                        target = field.target;
                    }
                    ImGui::PopStyleColor();
                    ImGui::SetItemTooltip("Select this entry");
                }
                else
                {
                    if (field.colour)
                    {
                        DrawSwatch(*field.colour);
                        ImGui::SameLine();
                    }
                    ImGui::TextWrapped("%s", field.strValue.c_str());
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        ImGui::PopID();
    }
    if (!m_details.strError.empty())
    {
        ImGui::SeparatorText("Content");
        ImGui::PushStyleColor(ImGuiCol_Text, palette::RUST_LIGHT);
        ImGui::TextWrapped("Not readable: %s", m_details.strError.c_str());
        ImGui::PopStyleColor();
    }
    if (target)
    {
        LogDebug("Following the link to entry {:08X}", *target);
    }
    return target;
}

} // namespace amber::explorer
