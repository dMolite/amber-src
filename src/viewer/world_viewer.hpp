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
#include "render/world_renderer.hpp"
#include "toolkit/entry_details.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/textures.hpp"
#include "world/camera.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

class CInput;

// A placement of the level as the overlay lists it.
struct SPlacementRow
{
    // The name of its key, else "(" model ")".
    std::string strName;
    std::string strClass;
    // Name and class in lower case, for searching.
    std::string strSearch;
};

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

    // Returns what was drawn.
    SDrawCounts Render(int iWidth, int iHeight, double dAlpha) const;

    // Where the camera looks around Z, in radians; the measuring run turns it.
    float GetCameraYaw() const
    {
        return m_camera.flYaw;
    }

    void SetCameraYaw(float flYaw)
    {
        m_camera.flYaw = flYaw;
    }

    // Shows the surface of the terrain, as the game does, if the level has
    // one; otherwise nothing changes.
    void ShowTerrainSurface();

    // Settings of the view, for the window title.
    std::string GetTitle() const;

    // Selects what lies at a point of the view, with flX from -1 at the left
    // to 1 at the right and flY from -1 at the bottom to 1 at the top;
    // flAspect is the width of the view by its height.
    void SelectAt(float flX, float flY, float flAspect);

    // Selects the placement at uPlacement of the level structure, also one
    // without a model to draw.
    void SelectPlacement(std::size_t uPlacement);

    // Selects nothing; returns false if nothing was selected.
    bool ClearSelection();

    EBoxView GetBoxView() const
    {
        return m_worldRenderer.GetBoxView();
    }

    void SetBoxView(EBoxView eView)
    {
        m_worldRenderer.SetBoxView(eView);
    }

    // Position of the selected placement in the level structure.
    std::optional<std::size_t> GetSelectedPlacement() const
    {
        return m_selectedPlacement;
    }

    // Turns the camera towards the selection and flies it there; walking
    // ends. Does nothing if the selection is not drawn.
    void FlyToSelection();

    // Where the selection lies in a view of the aspect flAspect; nothing
    // without one that is drawn.
    std::optional<SViewCircle> GetSelectionCircle(float flAspect) const;

    // Lines from the selected trigger to the placements it names and from the
    // triggers that name the selection to it, in a view of the aspect
    // flAspect.
    std::vector<SViewLine> GetTriggerLines(float flAspect) const;

    // The placements in the order of the level structure; empty without it.
    const std::vector<SPlacementRow>& GetPlacementRows() const
    {
        return m_vecPlacementRows;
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
    void Select(const SWorldHit& hit);
    // Selects the placement at uScene of SLevel::vecPlacements, if any.
    void SelectDrawn(std::optional<std::size_t> uScene);
    // Reads name and details of m_selectedPlacement.
    void DescribeSelection();
    // The rows of the placement list, after loading.
    void BuildPlacementRows();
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
    // The triggers of m_structure; empty without it.
    toolkit::SLevelTriggers m_triggers;
    CWorldRenderer m_worldRenderer;
    SFlyCamera m_camera;
    SVector3 m_previousPosition = {0.0F, 0.0F, 0.0F};
    CPlayerController m_player;
    bool m_bWalking = false;
    // For the title: the result of the last inspection.
    std::string m_strInspected;
    std::string m_strSelected;
    // A position in the level structure, or for a level without it in
    // SLevel::vecPlacements.
    std::optional<std::size_t> m_selectedPlacement;
    std::vector<SPlacementRow> m_vecPlacementRows;
    CCameraFlight m_flight;
    std::optional<toolkit::SEntryDetails> m_selectedDetails;
    // Seconds since loading, moves the clouds.
    float m_flTime = 0.0F;
};

} // namespace amber
