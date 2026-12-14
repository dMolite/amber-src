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
#include "toolkit/placement_details.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <optional>

namespace amber::explorer
{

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

void CPropertiesPanel::SetScene(const toolkit::SSceneIndex* pScene)
{
    m_pScene = pScene;
    m_shown.reset();
}

void CPropertiesPanel::SetStructure(const toolkit::SLevelStructure* pStructure,
                                    const toolkit::SLevelTriggers* pTriggers)
{
    m_pStructure = pStructure;
    m_pTriggers = pTriggers;
    m_shown.reset();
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

void CPropertiesPanel::SetAudio(const toolkit::SAudioFile* pAudio, const toolkit::SSoundNames* pNames)
{
    m_pAudio = pAudio;
    m_pSoundNames = pNames;
    // The names of the sound shown may have come.
    m_shown.reset();
}

SPropertiesLink CPropertiesPanel::Draw(const char* szName, bool* pOpen, const SPropertiesSubject& subject,
                                       const formats::SImage* pImage, std::optional<std::size_t> activeLine)
{
    SPropertiesLink link;
    if (ImGui::Begin(szName, pOpen))
    {
        const bool bEntry = subject.eKind == SPropertiesSubject::EKind::ENTRY && m_pContainer != nullptr &&
                            subject.uIndex < m_pContainer->GetEntries().size();
        const bool bTexture = subject.eKind == SPropertiesSubject::EKind::TEXTURE && m_pContainer != nullptr &&
                              m_pTextures != nullptr && subject.uIndex < m_pTextures->list.vecTextures.size();
        const bool bSound = subject.eKind == SPropertiesSubject::EKind::SOUND && m_pAudio != nullptr &&
                            subject.uIndex < m_pAudio->archive.vecEntries.size();
        const bool bPlacement = subject.eKind == SPropertiesSubject::EKind::PLACEMENT && m_pContainer != nullptr &&
                                m_pStructure != nullptr && subject.uIndex < m_pStructure->vecPlacements.size();
        if ((m_pContainer == nullptr || !m_references) && m_pAudio == nullptr)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "No file open");
        }
        else if (!bEntry && !bTexture && !bSound && !bPlacement)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "Nothing selected");
        }
        else
        {
            UpdateDetails(subject, pImage);
            link = DrawDetails(activeLine);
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
    m_view.Reset();
    if (subject.eKind == SPropertiesSubject::EKind::SOUND)
    {
        m_details = toolkit::DescribeSound(*m_pAudio, subject.uIndex, m_pSoundNames);
        if (m_pStructure != nullptr && m_pTriggers != nullptr)
        {
            toolkit::AddSoundTriggers(*m_pStructure, *m_pTriggers,
                                      m_pAudio->archive.vecEntries[subject.uIndex].uSoundId, m_details);
        }
        LogDebug("Properties of sound {:08X}: {} sections", m_pAudio->archive.vecEntries[subject.uIndex].uSoundId,
                 m_details.vecSections.size());
        return;
    }
    if (subject.eKind == SPropertiesSubject::EKind::TEXTURE)
    {
        m_details = toolkit::DescribeTexture(*m_pContainer, *m_pTextures, subject.uIndex,
                                             m_textureUses ? &*m_textureUses : nullptr, pImage);
        LogDebug("Properties of texture {:08X}: {} sections",
                 m_pTextures->list.vecTextures[subject.uIndex].pRecord->uTextureId, m_details.vecSections.size());
        return;
    }
    if (subject.eKind == SPropertiesSubject::EKind::PLACEMENT)
    {
        m_details = toolkit::DescribePlacement(*m_pContainer, *m_pStructure, subject.uIndex, m_pTriggers);
        LogDebug("Properties of placement {} '{}'", subject.uIndex,
                 m_pStructure->vecPlacements[subject.uIndex].strName);
        return;
    }
    const formats::SContainerEntry& entry = m_pContainer->GetEntries()[subject.uIndex];
    const toolkit::CTextureFinder* pFinder =
        m_pTextures != nullptr && m_pTextures->finder ? &*m_pTextures->finder : nullptr;
    m_details = toolkit::DescribeEntry(*m_pContainer, entry, *m_references, pFinder, m_pScene);
    LogDebug("Properties of entry {:08X}: {} sections{}", entry.uId, m_details.vecSections.size(),
             m_details.strError.empty() ? "" : ", content not readable");
}

// One table per section: the label muted, the value as text or as a link. The
// label of a field that counts a list opens the list below it.
SPropertiesLink CPropertiesPanel::DrawDetails(std::optional<std::size_t> activeLine)
{
    return m_view.Draw(m_details, activeLine);
}

} // namespace amber::explorer
