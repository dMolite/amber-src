/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_details.hpp
 * Purpose: What the parsers read from one entry of a container or one texture
 *          of a level, as labelled text for the properties of the explorer,
 *          with the references to other blocks (object -> geometry and
 *          mapping, mapping and polygon model -> material, region -> objects
 *          and value table, material slot -> texture) in both directions.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/texture.hpp"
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
    std::optional<std::uint32_t> target;
    // Set for a colour (red, green, blue, 0 to 255 each), which the explorer
    // shows as a swatch beside the value.
    std::optional<std::array<std::uint8_t, 3>> colour;
    // Set for the texture of a material slot that is found in the texture files
    // of the level: its texture ID.
    std::optional<std::uint32_t> texture;
};

struct SEntrySection
{
    std::string strTitle;
    std::vector<SEntryField> vecFields;
};

struct SEntryDetails
{
    // "Entry" with the directory fields, then one section for the content of
    // the block, then "Used by" if other blocks refer to it.
    std::vector<SEntrySection> vecSections;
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

// pTextures finds the textures of material slots; without it (no texture files)
// the names stay plain text.
SEntryDetails DescribeEntry(const formats::CContainer& container, const formats::SContainerEntry& entry,
                            const CReferenceIndex& references, const CTextureFinder* pTextures = nullptr);

// "Texture" with the fields of the texture at uIndex in textures.list, then
// "Used by" with the material slots of pUses that show it. pImage, the decoded
// texture if at hand, adds relief and transparency.
SEntryDetails DescribeTexture(const formats::CContainer& container, const SLevelTextures& textures, std::size_t uIndex,
                              const CTextureUseIndex* pUses, const formats::SImage* pImage);

} // namespace amber::toolkit
