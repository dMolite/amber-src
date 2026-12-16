/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_cache.hpp
 * Purpose: The textures of a level in a scene renderer: each texture ID is
 *          decoded once and handed over once, then found by its number.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/texture.hpp"
#include "render/scene_renderer.hpp"
#include "toolkit/textures.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace amber
{

class CTextureCache
{
public:
    // Both have to outlive the cache; pTextures may be nullptr, then no
    // texture is found.
    CTextureCache(CSceneRenderer& renderer, const toolkit::SLevelTextures* pTextures);

    // The number of the texture in the renderer, decoding and handing it over
    // the first time; nothing if it cannot be decoded, which is tried once.
    std::optional<std::size_t> Find(std::uint32_t uTextureId);

    // Hands over a texture decoded elsewhere, ahead of the models that use it.
    // Without pImage it counts as one that cannot be decoded, for strError.
    void AddDecoded(std::uint32_t uTextureId, const formats::SImage* pImage, const std::string& strError);

    // Counts a material slot that names a texture which cannot be shown.
    void CountMissing()
    {
        ++m_uMissing;
    }

    // Material slots counted by CountMissing.
    std::size_t GetMissingCount() const
    {
        return m_uMissing;
    }

    // Textures handed to the renderer.
    std::size_t GetTextureCount() const
    {
        return m_textureNumbers.size();
    }

private:
    CSceneRenderer& m_renderer;
    const toolkit::SLevelTextures* m_pTextures;
    // Texture ID to its number in the renderer.
    std::unordered_map<std::uint32_t, std::size_t> m_textureNumbers;
    // Textures that cannot be decoded, so that they are tried only once.
    std::unordered_set<std::uint32_t> m_failed;
    std::size_t m_uMissing = 0;
};

} // namespace amber
