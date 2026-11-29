/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level.hpp
 * Purpose: Loads what the viewers show of a level: the models, their materials
 *          and the placements.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/terrain.hpp"
#include "render/mesh_data.hpp"
#include "render/scene_renderer.hpp"
#include "viewer/level_textures.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace amber
{

// One material slot of a model.
struct SLevelSlot
{
    // Colour of the material, channels 0 to 1.
    SVector3 colour;
    // Empty if the slot has no texture or it was not found.
    std::optional<std::uint32_t> uTextureId;
    // True if the material names a texture.
    bool bNamesTexture;
    // True if that is the texture of an occluder.
    bool bOccluder;
};

struct SLevelModel
{
    std::string strName;
    SMesh mesh;
    // Empty without a material.
    std::vector<SLevelSlot> vecSlots;
    bool bHasMapping;
    // All its surfaces only hide what lies behind them.
    bool bOccluder = false;
};

struct SLevelPlacement
{
    // Position in SLevel::vecModels.
    std::size_t uModel;
    SVector3 position;
    // Angles around X, Y and Z in radians.
    SVector3 rotation;
    float flScale;
    // True for objects without a material, occluders, triggers, the sky object and
    // placements with the property "Visible" set to false.
    bool bHidden;
};

// Fog as a start trigger of the level sets it.
struct SLevelFog
{
    // Channels 0 to 1.
    SVector3 colour;
    // The property "FogHalf". Its unit is not known.
    float flHalf;
};

// Sky as a start trigger of the level sets it. The meaning of the values is our
// interpretation of the property names.
struct SLevelSky
{
    float flHeight;
    float flScale;
    // "FogNear" and "FogFar": where the sky starts to fade into the fog and
    // where it is covered completely.
    float flFogNear;
    float flFogFar;
    SVector2 wind;
};

struct SLevel
{
    std::vector<SLevelModel> vecModels;
    std::vector<SLevelPlacement> vecPlacements;
    std::optional<SLevelFog> fog;
    std::optional<SLevelSky> sky;
    // Texture of the sky object.
    std::optional<std::uint32_t> uSkyTextureId;
    // From the file which the level names for its terrain.
    std::optional<formats::STerrain> terrain;
};

// Reads a .grf file (UTF-8 path). textures has to be loaded for the same level,
// if it has textures; they are connected with its materials here. Returns
// nothing and logs the reason.
std::optional<SLevel> LoadLevel(const std::string& strPath, CLevelTextures& textures);

// Hands models to a renderer and decodes each of their textures once.
class CLevelUploader
{
public:
    // Both have to outlive the uploader.
    CLevelUploader(CSceneRenderer& renderer, const CLevelTextures& textures);

    // Returns the number of the model in the renderer. For overlay see
    // CSceneRenderer::AddModel.
    std::size_t Add(const SLevelModel& model, bool bOverlay = false);

    // Textures that materials name but which could not be shown.
    std::size_t GetMissingCount() const
    {
        return m_uMissing;
    }

    CSceneRenderer& GetRenderer()
    {
        return m_renderer;
    }

    std::size_t GetTextureCount() const
    {
        return m_textureNumbers.size();
    }

private:
    CSceneRenderer& m_renderer;
    const CLevelTextures& m_textures;
    // Texture ID to its number in the renderer.
    std::unordered_map<std::uint32_t, std::size_t> m_textureNumbers;
    std::size_t m_uMissing = 0;
};

} // namespace amber
