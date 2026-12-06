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
    m_textureUses.reset();
    if (pContainer != nullptr)
    {
        const CStopwatch indexTime;
        m_references.emplace(*pContainer);
        LogDebug("Reference index built in {:.1f} ms", indexTime.GetMilliseconds());
    }
}

void CPropertiesPanel::SetTextures(const toolkit::SLevelTextures* pTextures)
{
    m_pTextures = pTextures;
    m_textureUses.reset();
    // The texture links of the entry shown change with it.
    m_shown.reset();
    if (m_pContainer != nullptr && pTextures != nullptr && pTextures->finder)
    {
        const CStopwatch indexTime;
        m_textureUses.emplace(*m_pContainer, *pTextures->finder);
        LogDebug("Texture use index built in {:.1f} ms", indexTime.GetMilliseconds());
    }
}

SPropertiesLink CPropertiesPanel::Draw(const char* szName, bool* pOpen, const SPropertiesSubject& subject,
                                       const formats::SImage* pImage)
{
    SPropertiesLink link;
    if (ImGui::Begin(szName, pOpen))
    {
        const bool bEntry = subject.eKind == SPropertiesSubject::EKind::ENTRY && m_pContainer != nullptr &&
                            subject.uIndex < m_pContainer->GetEntries().size();
        const bool bTexture = subject.eKind == SPropertiesSubject::EKind::TEXTURE && m_pContainer != nullptr &&
                              m_pTextures != nullptr && subject.uIndex < m_pTextures->list.vecTextures.size();
        if (m_pContainer == nullptr || !m_references)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "No file open");
        }
        else if (!bEntry && !bTexture)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "Nothing selected");
        }
        else
        {
            UpdateDetails(subject, pImage);
            link = DrawDetails();
        }
    }
    ImGui::End();
    return link;
}

void CPropertiesPanel::UpdateDetails(const SPropertiesSubject& subject, const formats::SImage* pImage)
{
    const bool bWithImage = pImage != nullptr && subject.eKind == SPropertiesSubject::EKind::TEXTURE;
    if (m_shown == subject && m_bShownWithImage == bWithImage)
    {
        return;
    }
    m_shown = subject;
    m_bShownWithImage = bWithImage;
    if (subject.eKind == SPropertiesSubject::EKind::TEXTURE)
    {
        m_details = toolkit::DescribeTexture(*m_pContainer, *m_pTextures, subject.uIndex,
                                             m_textureUses ? &*m_textureUses : nullptr, pImage);
        LogDebug("Properties of texture {:08X}: {} sections",
                 m_pTextures->list.vecTextures[subject.uIndex].pRecord->uTextureId, m_details.vecSections.size());
        return;
    }
    const formats::SContainerEntry& entry = m_pContainer->GetEntries()[subject.uIndex];
    const toolkit::CTextureFinder* pFinder =
        m_pTextures != nullptr && m_pTextures->finder ? &*m_pTextures->finder : nullptr;
    m_details = toolkit::DescribeEntry(*m_pContainer, entry, *m_references, pFinder);
    LogDebug("Properties of entry {:08X}: {} sections{}", entry.uId, m_details.vecSections.size(),
             m_details.strError.empty() ? "" : ", content not readable");
}

// One table per section: the label muted, the value as text or as a link.
SPropertiesLink CPropertiesPanel::DrawDetails()
{
    SPropertiesLink link;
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
                if (field.target || field.texture)
                {
                    ImGui::PushStyleColor(ImGuiCol_TextLink, palette::AMBER);
                    if (ImGui::TextLink(field.strValue.c_str()))
                    {
                        link = {field.target, field.texture};
                    }
                    ImGui::PopStyleColor();
                    ImGui::SetItemTooltip(field.target ? "Select this entry" : "Show this texture");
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
    if (link.entry)
    {
        LogDebug("Following the link to entry {:08X}", *link.entry);
    }
    if (link.texture)
    {
        LogDebug("Following the link to texture {:08X}", *link.texture);
    }
    return link;
}

} // namespace amber::explorer
