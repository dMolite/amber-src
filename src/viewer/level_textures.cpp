/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_textures.cpp
 * Purpose: Finding and loading the texture files of a level.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/level_textures.hpp"

#include "core/log.hpp"

#include <SDL3/SDL.h>

namespace amber
{

namespace
{

// The texture files of a level are named after it.
constexpr std::string_view FILE_SUFFIX = "-130";

// Reads the file with this name in the directory, ignoring the case of the name,
// which differs between the files of a level.
std::optional<std::vector<std::uint8_t>> ReadSibling(const std::string& strDirectory, const std::string& strName)
{
    int iCount = 0;
    char** pMatches = SDL_GlobDirectory(strDirectory.c_str(), strName.c_str(), SDL_GLOB_CASEINSENSITIVE, &iCount);
    if (pMatches == nullptr || iCount == 0)
    {
        SDL_free(static_cast<void*>(pMatches));
        LogWarning("No file '{}' in '{}'", strName, strDirectory);
        return std::nullopt;
    }
    const std::string strPath = strDirectory + "/" + pMatches[0];
    SDL_free(static_cast<void*>(pMatches));

    std::size_t uSize = 0;
    void* pFile = SDL_LoadFile(strPath.c_str(), &uSize);
    if (pFile == nullptr)
    {
        LogWarning("Cannot read '{}': {}", strPath, SDL_GetError());
        return std::nullopt;
    }
    const auto* pBytes = static_cast<const std::uint8_t*>(pFile);
    std::vector<std::uint8_t> vecData(pBytes, pBytes + uSize);
    SDL_free(pFile);
    return vecData;
}

} // namespace

bool CLevelTextures::Load(const std::string& strLevelPath)
{
    const std::size_t uSeparator = strLevelPath.find_last_of("/\\");
    const std::string strDirectory = uSeparator == std::string::npos ? "." : strLevelPath.substr(0, uSeparator);
    const std::string strFile = strLevelPath.substr(uSeparator == std::string::npos ? 0 : uSeparator + 1);
    const std::string strLevel = strFile.substr(0, strFile.find_last_of('.'));

    const std::string strBase = strLevel + std::string(FILE_SUFFIX);
    const auto directoryFile = ReadSibling(strDirectory, strBase + ".pid");
    const auto pixelFile = ReadSibling(strDirectory, strBase + ".spz");
    if (!directoryFile || !pixelFile)
    {
        return false;
    }

    std::string strError;
    auto directory = formats::ParseTextureDirectory(*directoryFile, strError);
    if (!directory)
    {
        LogWarning("Cannot load the texture directory: {}", strError);
        return false;
    }
    auto pixels = formats::UnpackTextureData(*pixelFile, strError);
    if (!pixels)
    {
        LogWarning("Cannot unpack the texture data: {}", strError);
        return false;
    }
    m_directory = std::move(*directory);
    m_vecPixels = std::move(*pixels);

    m_uStartValue.reset();
    m_baseRecords.clear();
    for (std::size_t i = 0; i < m_directory.vecRecords.size(); ++i)
    {
        if (m_directory.vecRecords[i].uMipSize == 0)
        {
            m_baseRecords.emplace(m_directory.vecRecords[i].uTextureId, i);
        }
    }
    LogInfo("Textures: {} images in '{}'", m_baseRecords.size(), strBase);
    return true;
}

void CLevelTextures::Identify(const std::vector<std::string>& vecNames)
{
    // Nothing was loaded, which has been reported already.
    if (m_baseRecords.empty())
    {
        return;
    }
    std::vector<std::uint32_t> vecIds;
    vecIds.reserve(m_baseRecords.size());
    for (const auto& [uId, uRecord] : m_baseRecords)
    {
        vecIds.push_back(uId);
    }
    m_uStartValue = formats::RecoverTextureStartValue(vecNames, vecIds);
    if (!m_uStartValue)
    {
        LogWarning("The textures of the level cannot be matched to its materials");
        return;
    }
    LogInfo("Textures: start value {:08x}", *m_uStartValue);
}

std::optional<std::uint32_t> CLevelTextures::Find(std::string_view strFirstName, std::string_view strThirdName,
                                                  const std::vector<float>& vecSuffixes) const
{
    if (strFirstName.empty() || !m_uStartValue)
    {
        return std::nullopt;
    }
    std::vector<float> vecCandidates = vecSuffixes;
    vecCandidates.insert(vecCandidates.end(), {1.0F, 0.0F});
    for (const float flSuffix : vecCandidates)
    {
        const std::uint32_t uId = formats::ComputeTextureId(strFirstName, strThirdName, flSuffix, *m_uStartValue);
        if (m_baseRecords.contains(uId))
        {
            return uId;
        }
    }
    return std::nullopt;
}

std::optional<formats::SImage> CLevelTextures::Decode(std::uint32_t uTextureId) const
{
    const auto it = m_baseRecords.find(uTextureId);
    if (it == m_baseRecords.end())
    {
        return std::nullopt;
    }
    std::string strError;
    auto image = formats::DecodeTexture(m_directory, m_directory.vecRecords[it->second], m_vecPixels, strError);
    if (!image)
    {
        LogWarning("Cannot decode texture {:08x}: {}", uTextureId, strError);
    }
    return image;
}

} // namespace amber
