/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_viewer.hpp
 * Purpose: Development view that shows all placements of a level with a free
 *          flying camera.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"
#include "render/scene_renderer.hpp"
#include "viewer/level.hpp"
#include "viewer/level_textures.hpp"

#include <cstddef>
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
    // Hands the grid of the terrain to the renderer, if the level has one.
    void UploadTerrainGrid();
    void PlaceCamera(const std::string& strObject);
    // Direction the camera looks in.
    SVector3 GetForward() const;
    // Draws the background for a camera at eye and returns the matching fog.
    SFog DrawBackground(const SVector3& eye, float flAspect) const;

    CSceneRenderer m_renderer;
    CLevelTextures m_textures;
    SLevel m_level;
    // Number of every level model in the renderer.
    std::vector<std::size_t> m_vecRendererModels;
    std::size_t m_uShownPlacements = 0;
    ERenderStyle m_eStyle = ERenderStyle::TEXTURED;
    // Position in ROTATION_CONVENTIONS.
    std::size_t m_uConvention = 0;
    bool m_bShowHidden = false;
    // Fog and sky, as far as the level has them.
    bool m_bAtmosphere = true;
    bool m_bShowTerrain = false;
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
