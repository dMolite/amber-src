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
#include "toolkit/textures.hpp"

#include <cstdint>
#include <optional>
#include <span>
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

    // Connects the loaded textures with the materials of the level: slots are
    // all slots of the level that name a texture, vecDiffuse all values of the
    // property "Diffuse". Without this no texture can be found. Logs the reason
    // if it fails.
    void Identify(std::span<const toolkit::STextureSlot> slots, std::vector<float> vecDiffuse);

    // True once textures can be found.
    bool IsUsable() const
    {
        return m_finder.has_value();
    }

    // Looks for the texture of a material slot, see toolkit::CTextureFinder.
    // Returns the texture ID.
    std::optional<std::uint32_t> Find(std::string_view strFirstName, std::string_view strThirdName,
                                      std::span<const float> vecSuffixes) const;

    // The base image of a texture found before. Returns nothing and logs the
    // reason if it cannot be decoded.
    std::optional<formats::SImage> Decode(std::uint32_t uTextureId) const;

private:
    formats::STextureDirectory m_directory;
    std::vector<std::uint8_t> m_vecPixels;
    // Texture ID to the record of its base image.
    std::unordered_map<std::uint32_t, std::size_t> m_baseRecords;
    // Set by Identify.
    std::optional<toolkit::CTextureFinder> m_finder;
};

} // namespace amber
