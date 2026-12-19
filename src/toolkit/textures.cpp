/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    textures.cpp
 * Purpose: Texture files of a level and the names of their textures, see
 *          textures.hpp.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/textures.hpp"

#include "formats/material.hpp"
#include "formats/text.hpp"
#include "formats/value_table.hpp"
#include "toolkit/file_names.hpp"
#include "toolkit/files.hpp"
#include "toolkit/png.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <utility>
#include <variant>

namespace amber::toolkit
{

namespace
{

// The texture files are named after the level with this ending.
constexpr std::string_view FILE_SUFFIX = "-130";

// Reads <strBase>.pid and the pixel data from folder: <strBase>.spz, packed as
// the game ships it, or else <strBase>.swp, the same data unpacked, as the
// game writes it beside itself and custom levels ship it.
std::optional<STextureFiles> ReadTextureFiles(const std::filesystem::path& folder, const std::string& strBase,
                                              std::string& strError, formats::CProgress* pProgress)
{
    const auto directoryPath = FindFileIgnoringCase(folder, strBase + ".pid");
    std::string strPixelName = strBase + ".spz";
    auto pixelPath = FindFileIgnoringCase(folder, strPixelName);
    const bool bPacked = pixelPath.has_value();
    if (!bPacked)
    {
        strPixelName = strBase + ".swp";
        pixelPath = FindFileIgnoringCase(folder, strPixelName);
    }
    if (!directoryPath || !pixelPath)
    {
        strError = "'" + strBase + ".pid' and '" + strBase + ".spz' or '" + strBase + ".swp' are not in '" +
                   folder.string() + "'";
        return std::nullopt;
    }
    const auto directoryData = ReadWholeFile(*directoryPath, pProgress);
    // Not const: the data of a .swp is moved on as it is.
    auto pixelData = directoryData ? ReadWholeFile(*pixelPath, pProgress) : std::nullopt;
    if (formats::IsCanceled(pProgress))
    {
        strError = formats::CANCELED;
        return std::nullopt;
    }
    if (!directoryData || !pixelData)
    {
        strError = "cannot read '" + strBase + ".pid' or '" + strPixelName + "'";
        return std::nullopt;
    }

    auto directory = formats::ParseTextureDirectory(*directoryData, strError);
    if (!directory)
    {
        strError = strBase + ".pid: " + strError;
        return std::nullopt;
    }
    std::string strPixelFile = PathToUtf8(pixelPath->filename());
    if (!bPacked)
    {
        return STextureFiles{std::move(*directory), std::move(*pixelData), std::move(strPixelFile), false};
    }
    formats::BeginPart(pProgress, "Unpacking " + strPixelFile, 0, formats::EProgressUnit::BYTES);
    auto pixels = formats::UnpackTextureData(*pixelData, strError, pProgress);
    if (!pixels)
    {
        if (!formats::IsCanceled(pProgress))
        {
            strError = strPixelName + ": " + strError;
        }
        return std::nullopt;
    }
    return STextureFiles{std::move(*directory), std::move(*pixels), std::move(strPixelFile), true};
}

} // namespace

std::optional<STextureFiles> LoadTextureFiles(const std::filesystem::path& levelFile, std::string& strError,
                                              formats::CProgress* pProgress)
{
    return ReadTextureFiles(FolderOf(levelFile), levelFile.stem().string() + std::string(FILE_SUFFIX), strError,
                            pProgress);
}

std::optional<STextureFiles> LoadTextureFilesFrom(const std::filesystem::path& directoryFile, std::string& strError,
                                                  formats::CProgress* pProgress)
{
    return ReadTextureFiles(FolderOf(directoryFile), directoryFile.stem().string(), strError, pProgress);
}

std::optional<std::filesystem::path> FindLevelBeside(const std::filesystem::path& file)
{
    auto level = FindFileIgnoringCase(FolderOf(file), file.stem().string() + ".grf");
    if (level && formats::EqualsIgnoringCase(level->filename().string(), file.filename().string()))
    {
        return std::nullopt;
    }
    return level;
}

std::vector<STextureSlot> CollectTextureSlots(const formats::CContainer& container)
{
    std::vector<STextureSlot> vecSlots;
    for (const formats::SContainerEntry& entry : container.GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::MATERIAL))
        {
            continue;
        }
        std::string strError;
        const auto material = formats::ParseMaterial(container.GetData(entry), strError);
        if (!material)
        {
            continue;
        }
        for (const formats::SMaterialSlot& slot : material->vecSlots)
        {
            const std::string* pFirst = container.FindName(slot.uTextureKeys[0]);
            const std::string* pThird = container.FindName(slot.uTextureKeys[2]);
            if (pFirst != nullptr && !pFirst->empty())
            {
                vecSlots.push_back({*pFirst, pThird != nullptr ? *pThird : std::string()});
            }
        }
    }
    return vecSlots;
}

std::vector<std::string> PlainTextureNames(std::span<const STextureSlot> slots)
{
    std::vector<std::string> vecNames;
    for (const STextureSlot& slot : slots)
    {
        if (slot.strThird.empty())
        {
            vecNames.push_back(slot.strFirst);
        }
    }
    return vecNames;
}

std::map<std::string, std::vector<std::string>> BumpMapsByFirstName(std::span<const STextureSlot> slots)
{
    std::map<std::string, std::vector<std::string>> bumpMaps;
    for (const STextureSlot& slot : slots)
    {
        if (slot.strThird.empty())
        {
            continue;
        }
        std::vector<std::string>& vecNames = bumpMaps[formats::ToLower(slot.strFirst)];
        if (std::find(vecNames.begin(), vecNames.end(), slot.strThird) == vecNames.end())
        {
            vecNames.push_back(slot.strThird);
        }
    }
    return bumpMaps;
}

std::vector<float> CollectDiffuseValues(const formats::CContainer& container)
{
    std::vector<float> vecValues;
    for (const formats::SContainerEntry& entry : container.GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::VALUE_TABLE))
        {
            continue;
        }
        std::string strError;
        const auto table = formats::ParseValueTable(container.GetData(entry), strError);
        if (!table)
        {
            continue;
        }
        for (const formats::SValue& value : table->vecValues)
        {
            const auto* pNumber = std::get_if<float>(&value.content);
            if (pNumber != nullptr && table->vecStrings[value.uName].strText == "Diffuse" &&
                std::find(vecValues.begin(), vecValues.end(), *pNumber) == vecValues.end())
            {
                vecValues.push_back(*pNumber);
            }
        }
    }
    return vecValues;
}

std::vector<float> TextureSuffixes(std::span<const float> vecDiffuse)
{
    std::vector<float> vecSuffixes(vecDiffuse.begin(), vecDiffuse.end());
    vecSuffixes.insert(vecSuffixes.end(), {1.0F, 0.0F});
    return vecSuffixes;
}

std::map<std::uint32_t, std::string> NameTextures(std::span<const STextureSlot> slots,
                                                  std::span<const float> vecDiffuse,
                                                  const std::unordered_set<std::uint32_t>& ids,
                                                  std::uint32_t uStartValue)
{
    const std::vector<float> vecSuffixes = TextureSuffixes(vecDiffuse);
    std::map<std::uint32_t, std::string> result;
    for (const STextureSlot& slot : slots)
    {
        for (const float flSuffix : vecSuffixes)
        {
            const std::uint32_t uId = formats::ComputeTextureId(slot.strFirst, slot.strThird, flSuffix, uStartValue);
            if (ids.contains(uId))
            {
                result.emplace(uId, slot.strFirst);
            }
        }
    }
    return result;
}

SLevelTextureList ListLevelTextures(const STextureFiles& files, std::span<const STextureSlot> slots,
                                    std::span<const float> vecDiffuse)
{
    // Mipmaps have their own records with the ID of their base image.
    std::vector<const formats::STextureRecord*> vecBase;
    std::unordered_set<std::uint32_t> ids;
    for (const formats::STextureRecord& record : files.directory.vecRecords)
    {
        if (record.uMipSize == 0 && ids.insert(record.uTextureId).second)
        {
            vecBase.push_back(&record);
        }
    }

    SLevelTextureList list;
    std::map<std::uint32_t, std::string> names;
    list.startValue =
        formats::RecoverTextureStartValue(PlainTextureNames(slots), std::vector<std::uint32_t>(ids.begin(), ids.end()));
    if (list.startValue)
    {
        names = NameTextures(slots, vecDiffuse, ids, *list.startValue);
        list.eMatch = ETextureMatch::MATCHED;
    }
    else
    {
        list.eMatch = slots.empty() ? ETextureMatch::NO_MATERIALS : ETextureMatch::NOT_MATCHED;
    }

    CUniqueNames fileNames;
    for (const formats::STextureRecord* pRecord : vecBase)
    {
        char szId[16];
        std::snprintf(szId, sizeof(szId), "%08X", pRecord->uTextureId);
        const auto it = names.find(pRecord->uTextureId);
        std::string strName = it != names.end() ? it->second : std::string();
        std::string strFile = strName.empty() ? szId : TextureFileBase(strName);
        if (strFile.empty() || !fileNames.TryClaim(strFile))
        {
            if (!strFile.empty())
            {
                strFile += '_';
            }
            strFile += szId;
            fileNames.TryClaim(strFile);
        }
        list.uNamed += strName.empty() ? 0 : 1;
        list.vecTextures.push_back({pRecord, std::move(strName), std::move(strFile)});
    }
    return list;
}

CTextureFinder::CTextureFinder(std::unordered_set<std::uint32_t> ids, std::uint32_t uStartValue,
                               std::span<const STextureSlot> slots, std::vector<float> vecDiffuse)
    : m_ids(std::move(ids)), m_uStartValue(uStartValue), m_bumpMaps(BumpMapsByFirstName(slots)),
      m_vecDiffuse(std::move(vecDiffuse))
{
}

std::optional<std::uint32_t> CTextureFinder::Find(std::string_view strFirstName, std::string_view strThirdName,
                                                  std::span<const float> vecSuffixes) const
{
    if (strFirstName.empty())
    {
        return std::nullopt;
    }
    if (const auto uId = FindExactly(strFirstName, strThirdName, vecSuffixes))
    {
        return uId;
    }
    if (!strThirdName.empty())
    {
        return std::nullopt;
    }
    const auto it = m_bumpMaps.find(formats::ToLower(strFirstName));
    if (it == m_bumpMaps.end())
    {
        return std::nullopt;
    }
    for (const std::string& strBumpMap : it->second)
    {
        if (const auto uId = FindExactly(strFirstName, strBumpMap, m_vecDiffuse))
        {
            return uId;
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> CTextureFinder::FindInLevel(std::string_view strFirstName,
                                                         std::string_view strThirdName) const
{
    return Find(strFirstName, strThirdName, m_vecDiffuse);
}

std::optional<std::uint32_t> CTextureFinder::FindExactly(std::string_view strFirstName, std::string_view strThirdName,
                                                         std::span<const float> vecSuffixes) const
{
    for (const float flSuffix : TextureSuffixes(vecSuffixes))
    {
        const std::uint32_t uId = formats::ComputeTextureId(strFirstName, strThirdName, flSuffix, m_uStartValue);
        if (m_ids.contains(uId))
        {
            return uId;
        }
    }
    return std::nullopt;
}

std::unique_ptr<SLevelTextures> LoadLevelTextures(const std::filesystem::path& levelFile,
                                                  const formats::CContainer& container, std::string& strError,
                                                  formats::CProgress* pProgress)
{
    auto files = LoadTextureFiles(levelFile, strError, pProgress);
    if (!files)
    {
        return nullptr;
    }
    return MatchLevelTextures(std::move(*files), container, pProgress);
}

std::unique_ptr<SLevelTextures> MatchLevelTextures(STextureFiles files, const formats::CContainer& names,
                                                   formats::CProgress* pProgress)
{
    formats::BeginPart(pProgress, "Matching the textures to the materials", 0);
    auto textures = std::make_unique<SLevelTextures>();
    textures->files = std::move(files);
    const std::vector<STextureSlot> vecSlots = CollectTextureSlots(names);
    std::vector<float> vecDiffuse = CollectDiffuseValues(names);
    textures->list = ListLevelTextures(textures->files, vecSlots, vecDiffuse);
    if (textures->list.startValue)
    {
        std::unordered_set<std::uint32_t> ids;
        for (const SLevelTexture& texture : textures->list.vecTextures)
        {
            ids.insert(texture.pRecord->uTextureId);
        }
        textures->finder.emplace(std::move(ids), *textures->list.startValue, vecSlots, std::move(vecDiffuse));
    }
    return textures;
}

const SLevelTexture* FindLevelTexture(const SLevelTextures& textures, std::uint32_t uTextureId)
{
    // A level has a few hundred textures, and callers keep what they decoded.
    const auto it =
        std::find_if(textures.list.vecTextures.begin(), textures.list.vecTextures.end(),
                     [uTextureId](const SLevelTexture& texture) { return texture.pRecord->uTextureId == uTextureId; });
    return it != textures.list.vecTextures.end() ? &*it : nullptr;
}

std::optional<formats::SImage> DecodeLevelTexture(const SLevelTextures& textures, std::uint32_t uTextureId,
                                                  std::string& strError)
{
    const SLevelTexture* pTexture = FindLevelTexture(textures, uTextureId);
    if (pTexture == nullptr)
    {
        strError = "the texture files have no texture with this ID";
        return std::nullopt;
    }
    return formats::DecodeTexture(textures.files.directory, *pTexture->pRecord, textures.files.vecPixels, strError);
}

std::vector<std::uint8_t> LightTexture(const formats::SImage& image, const CLightDirection& light)
{
    constexpr float AMBIENT = 0.25F;
    constexpr float NORMAL_ZERO = 128.0F;
    constexpr float NORMAL_RANGE = 127.0F;

    // Mirrored to the front, and straight from the front if it has no direction.
    std::array<float, 3> direction = {light[0], light[1], std::abs(light[2])};
    const float flLength = std::hypot(direction[0], direction[1], direction[2]);
    if (flLength > 0.0F)
    {
        for (float& flPart : direction)
        {
            flPart /= flLength;
        }
    }
    else
    {
        direction = {0.0F, 0.0F, 1.0F};
    }

    const bool bRelief = image.vecNormals.size() == image.vecRgba.size();
    std::vector<std::uint8_t> vecLit(image.vecRgba.size());
    for (std::size_t uTexel = 0; uTexel + 3 < image.vecRgba.size(); uTexel += 4)
    {
        float flDiffuse = direction[2];
        if (bRelief)
        {
            const float flX = (static_cast<float>(image.vecNormals[uTexel]) - NORMAL_ZERO) / NORMAL_RANGE;
            const float flY = (static_cast<float>(image.vecNormals[uTexel + 1]) - NORMAL_ZERO) / NORMAL_RANGE;
            const float flZ = (static_cast<float>(image.vecNormals[uTexel + 2]) - NORMAL_ZERO) / NORMAL_RANGE;
            const float flNormal = std::hypot(flX, flY, flZ);
            if (flNormal > 0.0F)
            {
                flDiffuse = std::max((flX * direction[0] + flY * direction[1] + flZ * direction[2]) / flNormal, 0.0F);
            }
        }
        const float flBrightness = AMBIENT + ((1.0F - AMBIENT) * flDiffuse);
        for (std::size_t uChannel = 0; uChannel < 3; ++uChannel)
        {
            const float flValue = static_cast<float>(image.vecRgba[uTexel + uChannel]) * flBrightness;
            vecLit[uTexel + uChannel] = static_cast<std::uint8_t>(std::clamp(std::lround(flValue), 0L, 255L));
        }
        vecLit[uTexel + 3] = image.vecRgba[uTexel + 3];
    }
    return vecLit;
}

std::optional<std::vector<std::uint8_t>> TextureToPng(const formats::SImage& image,
                                                      std::span<const std::uint8_t> vecPixels)
{
    const std::size_t uRowBytes = static_cast<std::size_t>(image.uWidth) * 4;
    if (vecPixels.size() != uRowBytes * image.uHeight)
    {
        return std::nullopt;
    }
    std::vector<std::uint8_t> vecTopDown;
    vecTopDown.reserve(vecPixels.size());
    for (std::size_t uRow = image.uHeight; uRow > 0; --uRow)
    {
        const auto itRow = vecPixels.begin() + static_cast<std::ptrdiff_t>((uRow - 1) * uRowBytes);
        vecTopDown.insert(vecTopDown.end(), itRow, itRow + static_cast<std::ptrdiff_t>(uRowBytes));
    }
    return BuildPng(image.uWidth, image.uHeight, vecTopDown);
}

} // namespace amber::toolkit
