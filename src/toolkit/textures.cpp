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

} // namespace

std::optional<STextureFiles> LoadTextureFiles(const std::filesystem::path& levelFile, std::string& strError)
{
    const std::filesystem::path folder = FolderOf(levelFile);
    const std::string strBase = levelFile.stem().string() + std::string(FILE_SUFFIX);
    const auto directoryPath = FindFileIgnoringCase(folder, strBase + ".pid");
    const auto pixelPath = FindFileIgnoringCase(folder, strBase + ".spz");
    if (!directoryPath || !pixelPath)
    {
        strError = "'" + strBase + ".pid' and '" + strBase + ".spz' are not in '" + folder.string() + "'";
        return std::nullopt;
    }
    const auto directoryData = ReadWholeFile(*directoryPath);
    const auto pixelData = ReadWholeFile(*pixelPath);
    if (!directoryData || !pixelData)
    {
        strError = "cannot read '" + strBase + ".pid' or '" + strBase + ".spz'";
        return std::nullopt;
    }

    auto directory = formats::ParseTextureDirectory(*directoryData, strError);
    if (!directory)
    {
        strError = strBase + ".pid: " + strError;
        return std::nullopt;
    }
    auto pixels = formats::UnpackTextureData(*pixelData, strError);
    if (!pixels)
    {
        strError = strBase + ".spz: " + strError;
        return std::nullopt;
    }
    return STextureFiles{std::move(*directory), std::move(*pixels)};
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

std::map<std::uint32_t, std::string> NameTextures(std::span<const STextureSlot> slots,
                                                  std::span<const float> vecDiffuse,
                                                  const std::unordered_set<std::uint32_t>& ids,
                                                  std::uint32_t uStartValue)
{
    std::vector<float> vecSuffixes(vecDiffuse.begin(), vecDiffuse.end());
    vecSuffixes.insert(vecSuffixes.end(), {1.0F, 0.0F});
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
    const auto uStartValue =
        formats::RecoverTextureStartValue(PlainTextureNames(slots), std::vector<std::uint32_t>(ids.begin(), ids.end()));
    if (uStartValue)
    {
        names = NameTextures(slots, vecDiffuse, ids, *uStartValue);
        list.bMatched = true;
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
