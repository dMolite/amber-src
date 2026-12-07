/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_viewer.hpp
 * Purpose: Development view that shows all placements of a level with a free
 *          flying camera or from the eyes of a walking player.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "game/player_controller.hpp"
#include "math/vector.hpp"
#include "render/scene_renderer.hpp"
#include "viewer/level.hpp"
#include "viewer/terrain_surface.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

class CInput;

// Needs the OpenGL context from Load until destruction.
class CWorldViewer
{
public:
    // Reads a .grf file (UTF-8 path) and the textures beside it. If strObject is
    // not empty, the camera starts at the first placement of a model whose name
    // contains it (ignoring case). Returns false and logs the reason.
    bool Load(const std::string& strPath, const std::string& strObject);

    // One simulation step. The mouse turns the camera while it is captured.
    // Returns true if the title changed.
    bool Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY);

    void Render(int iWidth, int iHeight, double dAlpha) const;

    // Settings of the view, for the window title.
    std::string GetTitle() const;

private:
    // Hands the transformations of the shown placements to the renderer.
    void UpdateInstances();
    // Gives every model which has a placement that is not drawn a second copy in
    // the colour of helper objects.
    void UploadHelperModels();
    // What of the terrain is drawn.
    enum class ETerrainView
    {
        OFF,
        // The surface, if one could be built.
        SURFACE,
        // The edges of the cells, on the surface or else flat.
        GRID,
    };

    // The surface with what lies on it.
    struct STerrainLook
    {
        // Numbers in the renderer: the surface and the objects laid onto it.
        std::vector<std::size_t> vecModels;
        std::vector<SVector3> vecLines;
        // The surface itself, to find where the camera looks at it.
        SMesh surface;
    };

    // Builds the surface and the grid of the terrain, if the level has one.
    void UploadTerrain(CLevelUploader& uploader);
    // Lays the flat terrain objects of the level onto the surface and adds them
    // to look.
    void UploadDrapedObjects(CLevelUploader& uploader, const SMesh& surface, STerrainLook& look);
    // Hands what the current view of the terrain shows to the renderer.
    void ApplyTerrainView();
    // Names what lies in the middle of the view, in the log and for the title.
    void Inspect();
    // A line about one placement: name, position and how it lies on the surface.
    std::string DescribePlacement(std::size_t uPlacement) const;
    // Marks the middle of the view.
    void DrawCrosshair(int iWidth, int iHeight) const;
    // Switches between flying and walking. Walking starts on the ground below
    // the camera and needs the surface of the terrain.
    void ToggleWalking();
    // Moves the camera for one step, flying or with the player.
    void MoveCamera(const CInput& input, float flSeconds);
    void PlaceCamera(const std::string& strObject);
    // Direction the camera looks in.
    SVector3 GetForward() const;
    // Draws the background for a camera at eye and returns the matching fog.
    SFog DrawBackground(const SVector3& eye, float flAspect) const;

    CSceneRenderer m_renderer;
    // Nothing if the level has no texture files.
    std::unique_ptr<toolkit::SLevelTextures> m_upTextures;
    SLevel m_level;
    // Number of every level model in the renderer.
    std::vector<std::size_t> m_vecRendererModels;
    // Per level model: the copy for placements which are not drawn, or no model.
    std::vector<std::size_t> m_vecHelperModels;
    std::size_t m_uShownPlacements = 0;
    ERenderStyle m_eStyle = ERenderStyle::TEXTURED;
    // Position in ROTATION_CONVENTIONS.
    std::size_t m_uConvention = 0;
    bool m_bShowHidden = false;
    // Fog and sky, as far as the level has them.
    bool m_bAtmosphere = true;
    ETerrainView m_eTerrainView = ETerrainView::OFF;
    // Nothing if there is no surface.
    std::optional<STerrainLook> m_terrainLook;
    // Per placement: it is a flat terrain object that the surface carries.
    std::vector<bool> m_vecDraped;
    // Heights of the surface in m_terrainLook.
    std::optional<CMeshHeights> m_ground;
    CPlayerController m_player;
    bool m_bWalking = false;

    // For the title: the result of the last inspection.
    std::string m_strInspected;
    bool m_bRelief = true;
    std::size_t m_uSkyTexture = NO_TEXTURE;
    // Seconds since loading, moves the clouds.
    float m_flTime = 0.0F;

    SVector3 m_position = {0.0F, 0.0F, 0.0F};
    SVector3 m_previousPosition = {0.0F, 0.0F, 0.0F};
    // Angle around Z, 0 looks along Y.
    float m_flYaw = 0.0F;
    float m_flPitch = -0.2F;
};

} // namespace amber
