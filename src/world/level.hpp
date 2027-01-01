/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level.hpp
 * Purpose: Loads what the engine and the tools show of a level: the models,
 *          their materials and the placements. Without OpenGL; the renderer
 *          gets the models through render/model_surfaces.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/progress.hpp"
#include "formats/region.hpp"
#include "formats/terrain.hpp"
#include "formats/value_table.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/textures.hpp"
#include "world/mesh_data.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

// One material slot of a model.
struct SLevelSlot
{
    // Color of the material, channels 0 to 1.
    SVector3 color;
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
    // The extra points of the model, the corners of a body around it; see
    // docs/formats/geometry.md.
    std::vector<SVector3> vecHull{};
    // The name of the model its textures come from, empty if they are its own.
    std::string strTemplate{};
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
    // Position in the region of the level, the same as in
    // toolkit::SLevelStructure::vecPlacements.
    std::size_t uPlacement;
    // True for triggers, which are hidden too.
    bool bTrigger = false;
    // True for the class CTerrainObj: flat objects which, by our
    // interpretation, are laid onto the terrain.
    bool bTerrainObject = false;
    // Where a location trigger reacts; nothing for all others.
    std::optional<toolkit::ETriggerVolume> volume{};
    // The size of what comes into the volume counts, not only a point.
    bool bWholeBody = false;
};

// Fog as a start trigger of the level sets it.
struct SLevelFog
{
    // Channels 0 to 1.
    SVector3 color;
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
    // Name of the terrain file without ending, empty if the level names none.
    std::string strTerrainName;
    // From the file which the level names for its terrain.
    std::optional<formats::STerrain> terrain;
};

// The model of one object of an open level, for a view of it without its
// placements: every value of "Diffuse" in the level is tried for its textures.
// pTemplate, if given, is the object it is a copy of, see
// toolkit::FindModelTemplates; a model without textures gets those of it.
// pTextures may be nullptr. Returns nothing if the object has no geometry that
// can be shown.
std::optional<SLevelModel> ReadLevelModel(const formats::CContainer& container, const formats::SContainerEntry& object,
                                          const toolkit::SLevelTextures* pTextures,
                                          const formats::SContainerEntry* pTemplate = nullptr);

// The models of a level and the placements of the ones that can be shown, with
// fog, sky and the name of the terrain as far as pTable tells. A model without
// textures gets those of the model that the property Mesh of its placement
// names, as for the copies of the animals. pTable may be
// nullptr if the value table cannot be read; pTextures may be nullptr. The
// terrain itself is not loaded. Returns nothing and logs the reason if the
// level has no model. pProgress, if given, gets a part counting the objects;
// nothing is returned, without a log, if it is canceled.
std::optional<SLevel> BuildLevel(const formats::CContainer& container,
                                 const std::vector<formats::SPlacement>& vecPlacements,
                                 const formats::SValueTable* pTable, const toolkit::SLevelTextures* pTextures,
                                 formats::CProgress* pProgress = nullptr);

// Reads a .grf file (UTF-8 path) and the texture files beside it into
// upTextures, matched to its materials. Missing textures are no failure:
// upTextures is then nullptr, or has no finder if they do not match. Returns
// nothing and logs the reason.
std::optional<SLevel> LoadLevel(const std::string& strPath, std::unique_ptr<toolkit::SLevelTextures>& upTextures);

// The same for the open container of the .grf file at strPath, which only
// serves to find the textures and the terrain beside it.
std::optional<SLevel> LoadLevel(const formats::CContainer& container, const std::string& strPath,
                                std::unique_ptr<toolkit::SLevelTextures>& upTextures);

// The texture files beside the .grf file at strPath, matched to the
// materials of container, with a log line about them; nullptr without them.
std::unique_ptr<toolkit::SLevelTextures> LoadLevelTextures(const formats::CContainer& container,
                                                           const std::string& strPath);

// The same with textures that are already loaded; pTextures may be nullptr.
// pProgress, if given, gets parts for the models and the terrain; nothing is
// returned, without a log, if it is canceled.
std::optional<SLevel> LoadLevel(const formats::CContainer& container, const std::string& strPath,
                                const toolkit::SLevelTextures* pTextures, formats::CProgress* pProgress = nullptr);

} // namespace amber
