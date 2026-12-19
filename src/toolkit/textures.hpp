/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    textures.hpp
 * Purpose: Loads the texture files of a level, finds which texture a name of
 *          a material stands for and lights a texture through its relief.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/progress.hpp"
#include "formats/texture.hpp"
#include "formats/texture_directory.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace amber::toolkit
{

struct STextureFiles
{
    formats::STextureDirectory directory;
    // Unpacked pixel data.
    std::vector<std::uint8_t> vecPixels;
    // The name of the file the pixels came from, such as "be-130.spz".
    std::string strPixelFile;
    // True for a .spz, which was unpacked; false for a .swp.
    bool bPacked = false;
};

// Reads <level>-130.pid and <level>-130.spz from the folder of the level file,
// whatever the case of their names; without the .spz the unpacked
// <level>-130.swp instead. Returns nothing and a reason in strError.
// pProgress, if given, gets a part for each file read and for unpacking, and
// the reason is formats::CANCELED if it is canceled; the same below.
std::optional<STextureFiles> LoadTextureFiles(const std::filesystem::path& levelFile, std::string& strError,
                                              formats::CProgress* pProgress = nullptr);

// Reads a texture directory (.pid) chosen by the user and the pixel data (.spz,
// or else .swp) of the same name beside it, whatever the case. Returns nothing
// and a reason in strError.
std::optional<STextureFiles> LoadTextureFilesFrom(const std::filesystem::path& directoryFile, std::string& strError,
                                                  formats::CProgress* pProgress = nullptr);

// The level (.grf) of the same name as file in its folder, whatever the case.
// Nothing if there is none or file is that level itself.
std::optional<std::filesystem::path> FindLevelBeside(const std::filesystem::path& file);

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

// The suffixes tried for the texture of a slot: the values of vecDiffuse, then
// 1.0 and 0.0.
std::vector<float> TextureSuffixes(std::span<const float> vecDiffuse);

// Texture ID to the first name of the first slot that leads to it, trying every
// suffix of TextureSuffixes(vecDiffuse). Only IDs in ids are taken.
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

// Whether the textures could be given the names of the materials.
enum class ETextureMatch
{
    MATCHED,
    // The file has no material slot that names a texture, like a .scn.
    NO_MATERIALS,
    // The names do not lead to the textures, for example texture files of
    // another level.
    NOT_MATCHED,
};

struct SLevelTextureList
{
    // In the order of the directory. Mipmaps are left out.
    std::vector<SLevelTexture> vecTextures;
    // The value the checksums of the level start with; nothing if the textures
    // cannot be matched to the materials at all.
    std::optional<std::uint32_t> startValue;
    ETextureMatch eMatch = ETextureMatch::NOT_MATCHED;
    std::size_t uNamed = 0;
};

SLevelTextureList ListLevelTextures(const STextureFiles& files, std::span<const STextureSlot> slots,
                                    std::span<const float> vecDiffuse);

// Finds the texture of a material slot among the base images of a level.
class CTextureFinder
{
public:
    // ids are the texture IDs of the base images, slots all slots of the level
    // and vecDiffuse all values of the property "Diffuse" in it.
    CTextureFinder(std::unordered_set<std::uint32_t> ids, std::uint32_t uStartValue,
                   std::span<const STextureSlot> slots, std::vector<float> vecDiffuse);

    // The names are the complete names of the first and third texture of the
    // slot, the third one empty without a bump map. vecSuffixes holds the values
    // of "Diffuse" of the placements that use the material; 1.0 and 0.0 are tried
    // after them. For some names the files have no texture without bump map,
    // but one with a bump map that other slots combine with the same first name;
    // that one is taken then (our interpretation, see docs/formats/texture.md).
    std::optional<std::uint32_t> Find(std::string_view strFirstName, std::string_view strThirdName,
                                      std::span<const float> vecSuffixes) const;

    // Like Find with every value of "Diffuse" in the level, for a material
    // without a placement in mind.
    std::optional<std::uint32_t> FindInLevel(std::string_view strFirstName, std::string_view strThirdName) const;

private:
    std::optional<std::uint32_t> FindExactly(std::string_view strFirstName, std::string_view strThirdName,
                                             std::span<const float> vecSuffixes) const;

    std::unordered_set<std::uint32_t> m_ids;
    std::uint32_t m_uStartValue;
    std::map<std::string, std::vector<std::string>> m_bumpMaps;
    std::vector<float> m_vecDiffuse;
};

// The textures of a level as the explorer shows them. The list points into the
// files, so the whole is kept behind a pointer and never copied.
struct SLevelTextures
{
    STextureFiles files;
    SLevelTextureList list;
    // Nothing if the textures cannot be matched to the materials.
    std::optional<CTextureFinder> finder;
};

// Loads the texture files beside levelFile and matches them to the materials of
// container. Returns nullptr and a reason in strError if the files cannot be
// read.
std::unique_ptr<SLevelTextures> LoadLevelTextures(const std::filesystem::path& levelFile,
                                                  const formats::CContainer& container, std::string& strError,
                                                  formats::CProgress* pProgress = nullptr);

// Matches texture files to the materials of names, which may be another file
// than the one the textures were found for. pProgress, if given, gets a part
// for it.
std::unique_ptr<SLevelTextures> MatchLevelTextures(STextureFiles files, const formats::CContainer& names,
                                                   formats::CProgress* pProgress = nullptr);

// The base image with this texture ID; nullptr if the files have none.
const SLevelTexture* FindLevelTexture(const SLevelTextures& textures, std::uint32_t uTextureId);

// Decodes the base image with this texture ID. Returns nothing and a reason in
// strError if the files have none or it cannot be decoded.
std::optional<formats::SImage> DecodeLevelTexture(const SLevelTextures& textures, std::uint32_t uTextureId,
                                                  std::string& strError);

// A direction of light: x along the columns, y along the rows of the texture and
// z out of its surface. It needs not have the length 1.
using CLightDirection = std::array<float, 3>;

// The colors of image (image.vecRgba, rows as in the file) lit like the
// renderer lights a surface with relief that faces the light: brightness
// 0.25 + 0.75 times the cosine between the light and the normal of the texel,
// with the surface itself as normal without relief. A light behind the surface
// counts like its mirror image in front of it. Alpha stays as it is.
std::vector<std::uint8_t> LightTexture(const formats::SImage& image, const CLightDirection& light);

// A PNG file of the colors (vecPixels = image.vecRgba) or of the relief
// (image.vecNormals). The game stores the rows from bottom to top, a PNG starts
// with the top row, so they are turned around; in the relief the y axis then
// points up in the picture. Returns nothing if the pixels do not fit the size.
std::optional<std::vector<std::uint8_t>> TextureToPng(const formats::SImage& image,
                                                      std::span<const std::uint8_t> vecPixels);

} // namespace amber::toolkit
