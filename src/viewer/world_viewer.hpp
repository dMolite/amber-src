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

#include "formats/container.hpp"
#include "game/player_controller.hpp"
#include "math/vector.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/textures.hpp"
#include "viewer/camera.hpp"
#include "viewer/level_scene.hpp"

#include <cstddef>
#include <memory>
#include <optional>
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

    // Selects what lies at a point of the view, with flX from -1 at the left
    // to 1 at the right and flY from -1 at the bottom to 1 at the top;
    // flAspect is the width of the view by its height.
    void SelectAt(float flX, float flY, float flAspect);

    // Position of the selected placement in SLevel::vecPlacements.
    std::optional<std::size_t> GetSelected() const
    {
        return m_scene.GetSelected();
    }

    // A line about the selected placement; empty without one.
    const std::string& GetSelectedLine() const
    {
        return m_strSelected;
    }

    // Name, class, position and property set of the selected placement;
    // nullptr without one or without the structure of the level.
    const toolkit::SEntryDetails* GetSelectedDetails() const
    {
        return m_selectedDetails ? &*m_selectedDetails : nullptr;
    }

private:
    // Names what lies in the middle of the view, in the log and for the title.
    void Inspect();
    // Highlights the object of hit in front of the surface, else the flat
    // object laid onto it, and reads its details.
    void Select(const SSceneHit& hit);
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

    // The open level file and its textures, which the scene uses; declared
    // first, so that they outlive it.
    std::optional<formats::CContainer> m_container;
    std::unique_ptr<toolkit::SLevelTextures> m_upTextures;
    // How the placements belong together, for their names and property sets.
    std::optional<toolkit::SLevelStructure> m_structure;
    CLevelScene m_scene;
    SFlyCamera m_camera;
    SVector3 m_previousPosition = {0.0F, 0.0F, 0.0F};
    CPlayerController m_player;
    bool m_bWalking = false;
    // For the title: the result of the last inspection.
    std::string m_strInspected;
    std::string m_strSelected;
    std::optional<toolkit::SEntryDetails> m_selectedDetails;
    // Seconds since loading, moves the clouds.
    float m_flTime = 0.0F;
};

} // namespace amber
