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
#include "toolkit/files.hpp"

#include <unordered_set>
#include <utility>

namespace amber
{

bool CLevelTextures::Load(const std::string& strLevelPath)
{
    std::string strError;
    auto files = toolkit::LoadTextureFiles(toolkit::PathFromUtf8(strLevelPath), strError);
    if (!files)
    {
        LogWarning("Cannot load the textures: {}", strError);
        return false;
    }
    m_directory = std::move(files->directory);
    m_vecPixels = std::move(files->vecPixels);

    m_finder.reset();
    m_baseRecords.clear();
    for (std::size_t i = 0; i < m_directory.vecRecords.size(); ++i)
    {
        if (m_directory.vecRecords[i].uMipSize == 0)
        {
            m_baseRecords.emplace(m_directory.vecRecords[i].uTextureId, i);
        }
    }
    LogInfo("Textures: {} images", m_baseRecords.size());
    return true;
}

void CLevelTextures::Identify(std::span<const toolkit::STextureSlot> slots, std::vector<float> vecDiffuse)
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
    const auto uStartValue = formats::RecoverTextureStartValue(toolkit::PlainTextureNames(slots), vecIds);
    if (!uStartValue)
    {
        LogWarning("The textures of the level cannot be matched to its materials");
        return;
    }
    LogInfo("Textures: start value {:08x}", *uStartValue);
    m_finder.emplace(std::unordered_set<std::uint32_t>(vecIds.begin(), vecIds.end()), *uStartValue, slots,
                     std::move(vecDiffuse));
}

std::optional<std::uint32_t> CLevelTextures::Find(std::string_view strFirstName, std::string_view strThirdName,
                                                  std::span<const float> vecSuffixes) const
{
    if (!m_finder)
    {
        return std::nullopt;
    }
    return m_finder->Find(strFirstName, strThirdName, vecSuffixes);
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
