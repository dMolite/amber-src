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
#include "toolkit/scene_blocks.hpp"
#include "toolkit/sound_list.hpp"
#include "toolkit/sound_names.hpp"
#include "toolkit/textures.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace amber::explorer
{

// The link the user clicked in the Properties panel.
struct SPropertiesLink
{
    // Block ID of an entry.
    std::optional<std::uint32_t> entry;
    // Texture ID of a texture.
    std::optional<std::uint32_t> texture;
    // Position of a placement in the level structure.
    std::optional<std::size_t> placement;
};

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
    // directory of the audio archive, or in the placements of the level.
    std::size_t uIndex = 0;

    bool operator==(const SPropertiesSubject&) const = default;
};

// A cell of one of the lists of the details.
struct SMarkedCell
{
    std::size_t uTable = 0;
    std::size_t uRow = 0;
    std::size_t uColumn = 0;

    bool operator==(const SMarkedCell&) const = default;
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

    // How the placements of the open level belong together, which must stay
    // valid until the next call; nullptr for other files.
    void SetStructure(const toolkit::SLevelStructure* pStructure);

    // The open audio archive and the names of its sounds, which must stay valid
    // until the next call; nullptr when no archive is open or no names are
    // known.
    void SetAudio(const toolkit::SAudioFile* pAudio, const toolkit::SSoundNames* pNames);

    // Draws the panel as window szName for subject. pImage is the decoded
    // texture if subject is one and it is at hand. activeLine is the subtitle
    // line of the sound to mark while it plays.
    SPropertiesLink Draw(const char* szName, bool* pOpen, const SPropertiesSubject& subject,
                         const formats::SImage* pImage, std::optional<std::size_t> activeLine = std::nullopt);

private:
    // Reads the details again if the subject or the image changed.
    void UpdateDetails(const SPropertiesSubject& subject, const formats::SImage* pImage);
    SPropertiesLink DrawDetails(std::optional<std::size_t> activeLine);
    // Ctrl+C in the panel copies the marked cell.
    void CopyMarkedCell() const;

    const formats::CContainer* m_pContainer = nullptr;
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    const toolkit::SAudioFile* m_pAudio = nullptr;
    const toolkit::SSceneIndex* m_pScene = nullptr;
    const toolkit::SLevelStructure* m_pStructure = nullptr;
    const toolkit::SSoundNames* m_pSoundNames = nullptr;
    std::optional<toolkit::CTextureUseIndex> m_textureUses;
    std::optional<toolkit::CReferenceIndex> m_references;
    // The details of m_shown, read when the subject changes.
    std::optional<SPropertiesSubject> m_shown;
    bool m_bShownWithImage = false;
    toolkit::SEntryDetails m_details;
    // The cell of a list that the user marked, which Ctrl+C copies.
    std::optional<SMarkedCell> m_marked;
};

} // namespace amber::explorer
