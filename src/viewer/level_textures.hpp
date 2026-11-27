/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_textures.hpp
 * Purpose: The textures of one level, loaded from the files that lie beside it.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/texture.hpp"
#include "formats/texture_directory.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace amber
{

class CLevelTextures
{
public:
    // strLevelPath is the path of the .grf file (UTF-8). Returns false and logs
    // the reason if the texture files cannot be read.
    bool Load(const std::string& strLevelPath);

    // Connects the loaded textures with the materials of the level. vecNames are
    // the names of first textures in slots without a third texture. Without this
    // no texture can be found. Logs the reason if it fails.
    void Identify(const std::vector<std::string>& vecNames);

    // True once textures can be found.
    bool IsUsable() const
    {
        return m_uStartValue.has_value();
    }

    // Looks for the texture of a material slot. vecSuffixes holds the values of
    // the property "Diffuse" of the placements that use the material; 1.0 and
    // 0.0 are tried after them. Returns the texture ID.
    std::optional<std::uint32_t> Find(std::string_view strFirstName, std::string_view strThirdName,
                                      const std::vector<float>& vecSuffixes) const;

    // The base image of a texture found before. Returns nothing and logs the
    // reason if it cannot be decoded.
    std::optional<formats::SImage> Decode(std::uint32_t uTextureId) const;

private:
    formats::STextureDirectory m_directory;
    std::vector<std::uint8_t> m_vecPixels;
    // Texture ID to the record of its base image.
    std::unordered_map<std::uint32_t, std::size_t> m_baseRecords;
    // Computed from the names and IDs of the level.
    std::optional<std::uint32_t> m_uStartValue;
};

} // namespace amber
