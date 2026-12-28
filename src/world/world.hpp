/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world.hpp
 * Purpose: A level as the engine knows it, without OpenGL: its placements
 *          with their models, the terrain surface and the flat objects laid
 *          onto it, and the questions about them, such as what a ray meets.
 *          Prepared on any thread; the world renderer draws it.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/progress.hpp"
#include "formats/texture.hpp"
#include "math/matrix.hpp"
#include "math/vector.hpp"
#include "toolkit/textures.hpp"
#include "world/camera.hpp"
#include "world/level.hpp"
#include "world/mesh_data.hpp"
#include "world/picking.hpp"
#include "world/terrain_object.hpp"
#include "world/terrain_surface.hpp"
#include "world/trigger_volume.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace amber
{

// Height above the surface at which a selected flat terrain object is shown.
constexpr float TERRAIN_OBJECT_LIFT = 0.02F;

// What of the world is shown, so that only that is found.
struct SShownParts
{
    // Objects which are not drawn in the game, other than triggers.
    bool bHidden = false;
    bool bTriggers = false;
    // The terrain surface; the flat objects laid onto it are then found on it.
    bool bTerrain = false;
};

// What a ray from the camera meets.
struct SWorldHit
{
    // Positions in SLevel::vecPlacements: the nearest shown object in front of
    // the surface, and the nearest one behind it, which the surface hides.
    std::optional<std::size_t> seen;
    std::optional<std::size_t> hidden;
    // Where the ray meets the surface, if the terrain is shown.
    std::optional<SVector3> ground;
    // The flat object laid onto the surface where the ray meets it, the one on
    // top if several lie there.
    std::optional<std::size_t> laid;
};

// Can be neither copied nor moved, as the heights refer to the surface.
class CWorld
{
public:
    // An empty world, before a level is loaded.
    CWorld() = default;
    // Triggers that react in a sphere are shown as one, see UseSphereModels.
    // surface is the terrain surface, if one could be built; vecDraped marks
    // per placement the flat objects laid onto it.
    CWorld(SLevel level, std::optional<SMesh> surface, std::vector<bool> vecDraped);

    CWorld(const CWorld&) = delete;
    CWorld& operator=(const CWorld&) = delete;
    CWorld(CWorld&&) = delete;
    CWorld& operator=(CWorld&&) = delete;

    const SLevel& GetLevel() const
    {
        return m_level;
    }

    // True if the level names a terrain file that could be read.
    bool HasTerrain() const
    {
        return m_level.terrain.has_value();
    }

    // True if a surface could be built from the terrain.
    bool HasSurface() const
    {
        return m_surface.has_value();
    }

    // The terrain surface, nullptr without one.
    const SMesh* GetSurface() const
    {
        return m_surface ? &*m_surface : nullptr;
    }

    // Heights of the terrain surface, nullptr without one.
    const CMeshHeights* GetGround() const
    {
        return m_ground ? &*m_ground : nullptr;
    }

    // True if the placement at uPlacement of SLevel::vecPlacements is a flat
    // object laid onto the surface.
    bool IsDraped(std::size_t uPlacement) const
    {
        return uPlacement < m_vecDraped.size() && m_vecDraped[uPlacement];
    }

    // Position in ROTATION_CONVENTIONS, by which the placements are turned.
    std::size_t GetConvention() const
    {
        return m_uConvention;
    }

    void SetConvention(std::size_t uConvention);

    // Where the placement at uPlacement of SLevel::vecPlacements puts its model.
    SMatrix4 GetPlacementTransform(std::size_t uPlacement) const;

    // True if the placement at uPlacement of SLevel::vecPlacements is shown.
    bool IsShown(std::size_t uPlacement, const SShownParts& shown) const;

    // What the ray meets of what is shown.
    SWorldHit Inspect(const SRay& ray, const SShownParts& shown) const;

    // The sphere around the placement at uPlacement of SLevel::vecPlacements.
    SBounds GetPlacementSphere(std::size_t uPlacement) const;

    // The volume of the location trigger at uPlacement of
    // SLevel::vecPlacements; nullptr for all others.
    const STriggerVolume* FindVolume(std::size_t uPlacement) const;

    // The location triggers in whose volume the player is, as positions in
    // SLevel::vecPlacements in rising order.
    std::vector<std::size_t> FindVolumesAround(const STriggerPlayer& player) const;

    // The position in SLevel::vecPlacements of the placement at uPlacement of
    // the region (toolkit::SLevelStructure::vecPlacements); nothing if it has
    // no model to draw.
    std::optional<std::size_t> FindPlacement(std::size_t uPlacement) const;

    // The middle of the placement at uPlacement of the region in the view of
    // camera; nothing if it has no model or lies behind the camera.
    std::optional<SViewCircle> ProjectPlacement(const SFlyCamera& camera, std::size_t uPlacement, float flAspect) const;

    // Lines between the middles of pairs of placements of the region in the
    // view of camera; pairs with a placement without a model or wholly behind
    // the camera are left out.
    std::vector<SViewLine> ProjectLinks(const SFlyCamera& camera,
                                        const std::vector<std::pair<std::size_t, std::size_t>>& vecLinks,
                                        float flAspect) const;

    // A line about one placement (position in SLevel::vecPlacements): name,
    // position and how it lies on the surface. strName, if given, names it
    // instead of its model.
    std::string DescribePlacement(std::size_t uPlacement, const std::string& strName = {}) const;

    // A line about a point of the surface and the flat objects lying there.
    std::string DescribeGround(const SVector3& point) const;

    // The flat objects laid onto the surface at point, the one on top first.
    std::vector<std::size_t> FindLaid(const SVector3& point) const;

    // Looks at the first visible placement of a model whose name contains
    // strObject (ignoring case), else from above at the middle of the level.
    SFlyCamera GetStartCamera(const std::string& strObject) const;

private:
    SLevel m_level;
    std::optional<SMesh> m_surface;
    // Heights of m_surface.
    std::optional<CMeshHeights> m_ground;
    std::vector<bool> m_vecDraped;
    // Per level model: the sphere around it before it is placed.
    std::vector<SBounds> m_vecModelBounds;
    // The location triggers by their position in SLevel::vecPlacements, in
    // rising order.
    std::vector<std::pair<std::size_t, STriggerVolume>> m_vecVolumes;
    std::size_t m_uConvention = 0;
};

// The flat terrain objects of a level, to be drawn from above onto the
// terrain.
struct STerrainObjects
{
    // All of them in world coordinates, object after object. Its material slots
    // are those of all the models used, one after another.
    SLevelModel model;
    // In the order of drawing: later ones cover earlier ones.
    std::vector<STerrainObject> vecObjects;
};

// The visible placements of the class CTerrainObj, as one model
// in world coordinates. Their heights do not matter: they are drawn from above
// onto the terrain, whatever their own height and shape. Nothing if there are
// none or pProgress is canceled.
std::optional<STerrainObjects> BuildTerrainObjects(const SLevel& level, formats::CProgress* pProgress = nullptr);

// What PrepareWorld reads and computes, without OpenGL, for the world renderer.
struct SPreparedWorld
{
    // UTF-8 path of the .grf file, for the log.
    std::string strPath;
    // Never null in a prepared world.
    std::unique_ptr<CWorld> upWorld;
    // Loaded by PrepareWorld itself when it was given no textures; may be
    // nullptr.
    std::unique_ptr<toolkit::SLevelTextures> upTextures;
    // The textures used: upTextures or those handed to PrepareWorld; may be
    // nullptr.
    const toolkit::SLevelTextures* pTextures = nullptr;
    std::optional<formats::SImage> sky;
    // The flat terrain objects, which are drawn onto the surface. Nothing
    // without a surface.
    std::optional<STerrainObjects> terrainObjects;
    // The edges of the terrain cells, two points per line: on the surface, or
    // without one flat at the middle height of the placements.
    std::vector<SVector3> vecTerrainLines;
};

// Reads a .grf file (UTF-8 path) and the textures beside it. Runs on any
// thread. Returns nothing and logs the reason. pProgress, if given, gets the
// parts of the work; nothing is returned, without a log, if it is canceled.
std::optional<SPreparedWorld> PrepareWorld(const std::string& strPath, formats::CProgress* pProgress = nullptr);

// The same for the open container of the .grf file at strPath, with textures
// that are already loaded. Both must outlive the world renderer; pTextures may
// be nullptr.
std::optional<SPreparedWorld> PrepareWorld(const formats::CContainer& container, const std::string& strPath,
                                           const toolkit::SLevelTextures* pTextures,
                                           formats::CProgress* pProgress = nullptr);

} // namespace amber
