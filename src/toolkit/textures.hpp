/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    textures.hpp
 * Purpose: Loads the texture files of a level and finds which texture a name
 *          of a material stands for.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/texture.hpp"
#include "formats/texture_directory.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

namespace amber::toolkit
{

struct STextureFiles
{
    formats::STextureDirectory directory;
    // Unpacked pixel data.
    std::vector<std::uint8_t> vecPixels;
};

// Reads <level>-130.pid and <level>-130.spz from the folder of the level file,
// whatever the case of their names. Returns nothing and a reason in strError.
std::optional<STextureFiles> LoadTextureFiles(const std::filesystem::path& levelFile, std::string& strError);

// The names of a material slot that names a texture.
struct STextureSlot
{
    std::string strFirst;
    // Empty without a bump map.
    std::string strThird;
};

// All slots of all materials of the level that name a texture.
std::vector<STextureSlot> CollectTextureSlots(const formats::CContainer& container);

// The first names of the slots without a third texture. They show how the
// textures of the level are numbered.
std::vector<std::string> PlainTextureNames(std::span<const STextureSlot> slots);

// The bump maps which slots combine with each first texture, found by the first
// name in lower case, each bump map once and in the order of the slots. For some
// names the combination without a bump map has no texture in the files (see
// docs/formats/texture.md); a combination with one of these bump maps has.
std::map<std::string, std::vector<std::string>> BumpMapsByFirstName(std::span<const STextureSlot> slots);

// All values of the property "Diffuse" in the value table of the level.
std::vector<float> CollectDiffuseValues(const formats::CContainer& container);

// Texture ID to the first name of the first slot that leads to it, trying every
// value of vecDiffuse, 1.0 and 0.0 as suffix. Only IDs in ids are taken.
std::map<std::uint32_t, std::string> NameTextures(std::span<const STextureSlot> slots,
                                                  std::span<const float> vecDiffuse,
                                                  const std::unordered_set<std::uint32_t>& ids,
                                                  std::uint32_t uStartValue);

// One base image of the level with the name a material gives it.
struct SLevelTexture
{
    // Points into the directory of the texture files the list was made from.
    const formats::STextureRecord* pRecord;
    // Name of the texture, empty if no material names it.
    std::string strName;
    // File name without ending, different for every texture of the list: the
    // picture name ("AAlberto01b8"), the ID in hexadecimal for a texture
    // without name, and "<name>_<ID>" for a second texture of the same name.
    std::string strFileBase;
};

struct SLevelTextureList
{
    // In the order of the directory. Mipmaps are left out.
    std::vector<SLevelTexture> vecTextures;
    // False if the textures cannot be matched to the materials at all.
    bool bMatched = false;
    std::size_t uNamed = 0;
};

SLevelTextureList ListLevelTextures(const STextureFiles& files, std::span<const STextureSlot> slots,
                                    std::span<const float> vecDiffuse);

// A PNG file of the colours (vecPixels = image.vecRgba) or of the relief
// (image.vecNormals). The game stores the rows from bottom to top, a PNG starts
// with the top row, so they are turned around; in the relief the y axis then
// points up in the picture. Returns nothing if the pixels do not fit the size.
std::optional<std::vector<std::uint8_t>> TextureToPng(const formats::SImage& image,
                                                      std::span<const std::uint8_t> vecPixels);

} // namespace amber::toolkit
