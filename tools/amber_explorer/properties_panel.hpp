/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    properties_panel.hpp
 * Purpose: The Properties panel of the explorer: what the parsers read from
 *          the selected entry, its lists as tables, and the blocks it refers
 *          to and that refer to it, as links that select the other block.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/texture.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/scene_blocks.hpp"
#include "toolkit/sound_collection.hpp"
#include "toolkit/sound_names.hpp"
#include "toolkit/textures.hpp"
#include "ui/details_view.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace amber::explorer
{

// The link the user clicked in the Properties panel.
using SPropertiesLink = ui::SDetailsLink;

// What the Properties panel describes: the entry, texture or sound the user
// chose last.
struct SPropertiesSubject
{
    enum class EKind
    {
        NONE,
        ENTRY,
        TEXTURE,
        SOUND,
        PLACEMENT,
    };
    EKind eKind = EKind::NONE;
    // Position in the directory or in the texture list of the level, or in the
    // directory of an audio archive, or in the placements of the level.
    std::size_t uIndex = 0;
    // Position of the open audio archive, for a sound.
    std::size_t uArchive = 0;

    // The place of the subject if it is a sound.
    std::optional<toolkit::SSoundPlace> GetSound() const
    {
        return eKind == EKind::SOUND ? std::optional(toolkit::SSoundPlace{uArchive, uIndex}) : std::nullopt;
    }

    bool operator==(const SPropertiesSubject&) const = default;
};

class CPropertiesPanel
{
public:
    // pContainer must stay valid until the next call; nullptr when no file is
    // open. Builds the index of the references once per file.
    void SetContainer(const formats::CContainer* pContainer);

    // The textures of the level, which must stay valid until the next call;
    // nullptr without texture files. Builds the index of the texture users.
    void SetTextures(const toolkit::SLevelTextures* pTextures);

    // The scene of the open .scn file, which must stay valid until the next
    // call; nullptr for other files.
    void SetScene(const toolkit::SSceneIndex* pScene);

    // How the placements of the open level belong together and its triggers,
    // which must stay valid until the next call; nullptr for other files.
    void SetStructure(const toolkit::SLevelStructure* pStructure, const toolkit::SLevelTriggers* pTriggers);

    // The open audio archives and the names of their sounds, which must stay
    // valid until the next call; nullptr when no archive is open or no names are
    // known. To be called again when an archive was added.
    void SetSounds(const toolkit::CSoundCollection* pSounds, const toolkit::SSoundNames* pNames);

    // Draws the panel as window szName for subject. pImage is the decoded
    // texture if subject is one and it is at hand. activeLine is the subtitle
    // line of the sound to mark while it plays.
    SPropertiesLink Draw(const char* szName, bool* pOpen, const SPropertiesSubject& subject,
                         const formats::SImage* pImage, std::optional<std::size_t> activeLine = std::nullopt);

private:
    // Reads the details again if the subject or the image changed.
    void UpdateDetails(const SPropertiesSubject& subject, const formats::SImage* pImage);
    SPropertiesLink DrawDetails(std::optional<std::size_t> activeLine);

    const formats::CContainer* m_pContainer = nullptr;
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    const toolkit::CSoundCollection* m_pSounds = nullptr;
    const toolkit::SSceneIndex* m_pScene = nullptr;
    const toolkit::SLevelStructure* m_pStructure = nullptr;
    const toolkit::SLevelTriggers* m_pTriggers = nullptr;
    const toolkit::SSoundNames* m_pSoundNames = nullptr;
    std::optional<toolkit::CTextureUseIndex> m_textureUses;
    std::optional<toolkit::CReferenceIndex> m_references;
    // The details of m_shown, read when the subject changes.
    std::optional<SPropertiesSubject> m_shown;
    bool m_bShownWithImage = false;
    toolkit::SEntryDetails m_details;
    ui::CDetailsView m_view;
};

} // namespace amber::explorer
