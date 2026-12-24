/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_details.hpp
 * Purpose: What the parsers read from one entry of a container or one texture
 *          of a level, as labelled text and tables for the properties of the
 *          explorer, with the references to other blocks (object -> geometry
 *          and mapping, mapping and polygon model -> material, region ->
 *          objects and value table, material slot -> texture) in both
 *          directions.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/texture.hpp"
#include "toolkit/sound_collection.hpp"
#include "toolkit/sound_list.hpp"
#include "toolkit/sound_names.hpp"
#include "toolkit/textures.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace amber::toolkit
{

struct SEntryField
{
    std::string strLabel;
    std::string strValue;
    // Block ID of the entry the field refers to, if it is in the container.
    std::optional<std::uint32_t> target{};
    // Set for a color (red, green, blue, 0 to 255 each), which the explorer
    // shows as a swatch beside the value.
    std::optional<std::array<std::uint8_t, 3>> color{};
    // Set for the texture of a material slot that is found in the texture files
    // of the level: its texture ID.
    std::optional<std::uint32_t> texture{};
    // Set for the number of items of a list: the position of its table in
    // SEntryDetails::vecTables, which the explorer opens below the field.
    std::optional<std::size_t> table{};
    // Set for a subtitle line of a sound: its position, so that the explorer can
    // mark the line while the sound plays.
    std::optional<std::size_t> subtitleLine{};
};

struct SEntrySection
{
    std::string strTitle;
    std::vector<SEntryField> vecFields;
};

// What the links of a table lead to.
enum class ETableLink
{
    // Block IDs of entries of the container.
    ENTRY,
    // Positions of placements in SLevelStructure::vecPlacements.
    PLACEMENT,
    // IDs of sounds in the sound archive.
    SOUND,
};

// A list in the content of a block, such as the points of a model: one row per
// item, as many cells per row as there are columns. The field with the number
// of items refers to it, and the explorer opens it there.
struct SEntryTable
{
    std::string strTitle;
    std::vector<std::string> vecColumns;
    // The cells row by row.
    std::vector<std::string> vecCells;
    // The column whose cells link to a block, if the table has one, and the
    // block of each row there; nothing for a row that links to none.
    std::optional<std::size_t> linkColumn;
    std::vector<std::optional<std::uint32_t>> vecTargets;
    ETableLink linkKind = ETableLink::ENTRY;

    std::size_t GetRowCount() const;
    const std::string& GetCell(std::size_t uRow, std::size_t uColumn) const;
};

// The table as text: the column names in the first line, then one line per row,
// the cells separated by tabs, so that a spreadsheet takes it as it is.
std::string TableToText(const SEntryTable& table);

struct SEntryDetails
{
    // "Entry" with the directory fields, then one section for the content of
    // the block, then "Used by" if other blocks refer to it.
    std::vector<SEntrySection> vecSections;
    // The lists in the content of the block; each belongs to the field of the
    // content with the same label as its title.
    std::vector<SEntryTable> vecTables;
    // Why the content could not be read; empty if it was read or the type has
    // no parser.
    std::string strError;
};

// For each block, the blocks that refer to it. Reads every object, mapping,
// geometry and region block once.
class CReferenceIndex
{
public:
    explicit CReferenceIndex(const formats::CContainer& container);

    // Block IDs in directory order, each once; empty if nothing refers to uId.
    std::span<const std::uint32_t> GetReferrers(std::uint32_t uId) const;

private:
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> m_referrers;
};

// A material slot that shows a texture.
struct STextureUse
{
    std::uint32_t uMaterialId = 0;
    std::size_t uSlot = 0;
};

// For each texture, the material slots that show it. Reads every material
// block once.
class CTextureUseIndex
{
public:
    CTextureUseIndex(const formats::CContainer& container, const CTextureFinder& finder);

    // In directory order of the materials, then by slot; empty if no slot shows
    // the texture.
    std::span<const STextureUse> GetUses(std::uint32_t uTextureId) const;

private:
    std::unordered_map<std::uint32_t, std::vector<STextureUse>> m_uses;
};

struct SSceneIndex;

// pTextures finds the textures of material slots; without it (no texture files)
// the names stay plain text. pScene, given for a scene file, describes its
// blocks.
SEntryDetails DescribeEntry(const formats::CContainer& container, const formats::SContainerEntry& entry,
                            const CReferenceIndex& references, const CTextureFinder* pTextures = nullptr,
                            const SSceneIndex* pScene = nullptr);

// "Texture" with the fields of the texture at uIndex in textures.list, then
// "Used by" with the material slots of pUses that show it. pImage, the decoded
// texture if at hand, adds relief and transparency.
SEntryDetails DescribeTexture(const formats::CContainer& container, const SLevelTextures& textures, std::size_t uIndex,
                              const CTextureUseIndex* pUses, const formats::SImage* pImage);

// "Sound" with the directory fields of the entry at the place and its format,
// "Same ID" with the other places of its ID, "Subtitles" with its lines, "Used
// by" with the properties of the levels that name it and "Sound materials" with
// the records of the tables of all archives that play it. pNames is nullptr when
// no level has named sounds yet.
SEntryDetails DescribeSound(const CSoundCollection& sounds, const SSoundPlace& place, const SSoundNames* pNames);

} // namespace amber::toolkit
