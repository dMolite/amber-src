/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_scene.hpp
 * Purpose: All placements of a level with its terrain, fog and sky, drawn for
 *          a camera that the caller moves.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "math/vector.hpp"
#include "render/mesh_data.hpp"
#include "render/scene_renderer.hpp"
#include "viewer/camera.hpp"
#include "viewer/level.hpp"
#include "viewer/picking.hpp"
#include "viewer/terrain_surface.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

// What of the terrain is drawn.
enum class ETerrainView
{
    OFF,
    // The surface, if one could be built.
    SURFACE,
    // The edges of the cells, on the surface or else flat.
    GRID,
};

// What a ray from the camera meets.
struct SSceneHit
{
    // Positions in SLevel::vecPlacements: the nearest shown object in front of
    // the surface, and the nearest one behind it, which the surface hides.
    std::optional<std::size_t> seen;
    std::optional<std::size_t> hidden;
    // Where the ray meets the surface, if the terrain is shown.
    std::optional<SVector3> ground;
};

// Needs the OpenGL context from Load until destruction.
class CLevelScene
{
public:
    static constexpr float VERTICAL_FOV = 1.0F;

    // Reads a .grf file (UTF-8 path) and the textures beside it. Returns false
    // and logs the reason.
    bool Load(const std::string& strPath);

    // The same for the open container of the .grf file at strPath, with
    // textures that are already loaded. pTextures may be nullptr; else it has
    // to outlive the scene.
    bool Load(const formats::CContainer& container, const std::string& strPath,
              const toolkit::SLevelTextures* pTextures);

    // Draws into the viewport 0, 0, iWidth, iHeight of the bound target.
    // flTime counts seconds and moves the clouds.
    void Render(const SFlyCamera& camera, int iWidth, int iHeight, float flTime) const;

    SSceneHit Inspect(const SRay& ray) const;

    // A line about one placement (position in SLevel::vecPlacements): name,
    // position and how it lies on the surface.
    std::string DescribePlacement(std::size_t uPlacement) const;

    // A line about a point of the surface and the flat objects lying there.
    std::string DescribeGround(const SVector3& point) const;

    // Looks at the first visible placement of a model whose name contains
    // strObject (ignoring case), else from above at the middle of the level.
    SFlyCamera GetStartCamera(const std::string& strObject) const;

    const SLevel& GetLevel() const
    {
        return m_level;
    }

    // Placements drawn with the current settings.
    std::size_t GetShownPlacements() const
    {
        return m_uShownPlacements;
    }

    // Heights of the terrain surface, nullptr without one.
    const CMeshHeights* GetGround() const
    {
        return m_ground ? &*m_ground : nullptr;
    }

    // True if the level names a terrain file that could be read.
    bool HasTerrain() const
    {
        return m_level.terrain.has_value();
    }

    // True if a surface could be built from the terrain.
    bool HasSurface() const
    {
        return m_terrainLook.has_value();
    }

    ERenderStyle GetStyle() const
    {
        return m_eStyle;
    }

    void SetStyle(ERenderStyle eStyle)
    {
        m_eStyle = eStyle;
    }

    bool IsShowingHidden() const
    {
        return m_bShowHidden;
    }

    // Objects which are not drawn in the game are shown as helper objects.
    void SetShowHidden(bool bShow);

    bool HasAtmosphere() const
    {
        return m_bAtmosphere;
    }

    // Fog and sky, as far as the level has them.
    void SetAtmosphere(bool bOn)
    {
        m_bAtmosphere = bOn;
    }

    bool HasRelief() const
    {
        return m_bRelief;
    }

    void SetRelief(bool bOn)
    {
        m_bRelief = bOn;
    }

    // Position in ROTATION_CONVENTIONS.
    std::size_t GetConvention() const
    {
        return m_uConvention;
    }

    void SetConvention(std::size_t uConvention);

    ETerrainView GetTerrainView() const
    {
        return m_eTerrainView;
    }

    void SetTerrainView(ETerrainView eView);

private:
    // The surface with what lies on it.
    struct STerrainLook
    {
        // Numbers in the renderer: the surface and the objects laid onto it.
        std::vector<std::size_t> vecModels;
        std::vector<SVector3> vecLines;
        // The surface itself, to find where the camera looks at it.
        SMesh surface;
    };

    // Hands a loaded level to the renderer; strPath only names it in the log.
    bool Upload(std::optional<SLevel> level, const std::string& strPath);
    // Hands the transformations of the shown placements to the renderer.
    void UpdateInstances();
    // Gives every model which has a placement that is not drawn a second copy in
    // the color of helper objects.
    void UploadHelperModels();
    // Builds the surface and the grid of the terrain, if the level has one.
    void UploadTerrain(CLevelUploader& uploader);
    // Lays the flat terrain objects of the level onto the surface and adds them
    // to look.
    void UploadDrapedObjects(CLevelUploader& uploader, const SMesh& surface, STerrainLook& look);
    // Hands what the current view of the terrain shows to the renderer.
    void ApplyTerrainView();
    // Draws the background for a camera at eye and returns the matching fog.
    SFog DrawBackground(const SFlyCamera& camera, float flAspect, float flTime) const;

    CSceneRenderer m_renderer;
    // Loaded by the scene itself, nothing if the level has no texture files.
    std::unique_ptr<toolkit::SLevelTextures> m_upTextures;
    // The textures used: m_upTextures or those handed over; may be nullptr.
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    SLevel m_level;
    // Number of every level model in the renderer.
    std::vector<std::size_t> m_vecRendererModels;
    // Per level model: the copy for placements which are not drawn, or no model.
    std::vector<std::size_t> m_vecHelperModels;
    std::size_t m_uShownPlacements = 0;
    ERenderStyle m_eStyle = ERenderStyle::TEXTURED;
    std::size_t m_uConvention = 0;
    bool m_bShowHidden = false;
    bool m_bAtmosphere = true;
    bool m_bRelief = true;
    ETerrainView m_eTerrainView = ETerrainView::OFF;
    // Nothing if there is no surface.
    std::optional<STerrainLook> m_terrainLook;
    // Per placement: it is a flat terrain object that the surface carries.
    std::vector<bool> m_vecDraped;
    // Heights of the surface in m_terrainLook.
    std::optional<CMeshHeights> m_ground;
    std::size_t m_uSkyTexture = NO_TEXTURE;
};

} // namespace amber
