/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_cache.cpp
 * Purpose: The textures of a level in a scene renderer, see
 *          texture_cache.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/texture_cache.hpp"

#include "core/log.hpp"

namespace amber
{

CTextureCache::CTextureCache(CSceneRenderer& renderer, const toolkit::SLevelTextures* pTextures)
    : m_renderer(renderer), m_pTextures(pTextures)
{
}

std::optional<std::size_t> CTextureCache::Find(std::uint32_t uTextureId)
{
    if (m_pTextures == nullptr)
    {
        return std::nullopt;
    }
    const auto it = m_textureNumbers.find(uTextureId);
    if (it != m_textureNumbers.end())
    {
        return it->second;
    }
    if (m_failed.contains(uTextureId))
    {
        return std::nullopt;
    }
    std::string strError;
    const auto image = toolkit::DecodeLevelTexture(*m_pTextures, uTextureId, strError);
    if (!image)
    {
        LogWarning("Cannot decode texture {:08x}: {}", uTextureId, strError);
        // Not tried again.
        m_failed.insert(uTextureId);
        return std::nullopt;
    }
    return m_textureNumbers.emplace(uTextureId, m_renderer.AddTexture(*image)).first->second;
}

void CTextureCache::AddDecoded(std::uint32_t uTextureId, const formats::SImage* pImage, const std::string& strError)
{
    if (m_textureNumbers.contains(uTextureId) || m_failed.contains(uTextureId))
    {
        return;
    }
    if (pImage == nullptr)
    {
        LogWarning("Cannot decode texture {:08x}: {}", uTextureId, strError);
        m_failed.insert(uTextureId);
        return;
    }
    m_textureNumbers.emplace(uTextureId, m_renderer.AddTexture(*pImage));
}

} // namespace amber
