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
#include "viewer/camera.hpp"
#include "viewer/level_scene.hpp"

#include <string>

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
    // Names what lies in the middle of the view, in the log and for the title.
    void Inspect();
    // Marks the middle of the view.
    static void DrawCrosshair(int iWidth, int iHeight);
    // Switches between flying and walking. Walking starts on the ground below
    // the camera and needs the surface of the terrain.
    void ToggleWalking();
    // Switches the terrain from off to the surface (or the grid without one),
    // to the grid and off again.
    void NextTerrainView();
    // Moves the camera for one step, flying or with the player.
    void MoveCamera(const CInput& input, float flSeconds);

    CLevelScene m_scene;
    SFlyCamera m_camera;
    SVector3 m_previousPosition = {0.0F, 0.0F, 0.0F};
    CPlayerController m_player;
    bool m_bWalking = false;
    // For the title: the result of the last inspection.
    std::string m_strInspected;
    // Seconds since loading, moves the clouds.
    float m_flTime = 0.0F;
};

} // namespace amber
