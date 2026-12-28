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
#include <string_view>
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

// One of the placements that a name fits.
struct SPlacementMatch
{
    // Position in the rows.
    std::size_t uPlacement = 0;
    // Counts from 1 to uCount, the number of all that fit.
    std::size_t uNumber = 0;
    std::size_t uCount = 0;
};

// The first placement after the one at uAfter, or the first of all, that is
// named strName; if none is, whose name contains strName. The case does not
// matter. After the last one it starts over, so that asking again with the
// result goes through all of them. Nothing if none fits.
std::optional<SPlacementMatch> FindPlacementRow(const std::vector<SPlacementRow>& vecRows, std::string_view strName,
                                                std::optional<std::size_t> uAfter);

// Needs the OpenGL context from Load until destruction.
class CWorldViewer
{
public:
    // Both must outlive the viewer. Changes of them show in the next picture;
    // the keys of the viewer change viewSettings.
    CWorldViewer(SViewSettings& viewSettings, const SCameraSettings& cameraSettings)
        : m_viewSettings(viewSettings), m_cameraSettings(cameraSettings)
    {
    }

    // Reads a .grf file (UTF-8 path) and the textures beside it. If strObject is
    // not empty, the camera starts at the first placement of a model whose name
    // contains it (ignoring case), else where the player begins the level.
    // Returns false and logs the reason.
    bool Load(const std::string& strPath, const std::string& strObject);

    // One simulation step. The mouse turns the camera while it is captured.
    void Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY);

    // Returns what was drawn.
    SDrawCounts Render(int iWidth, int iHeight, double dAlpha);

    // Where the camera looks around Z, in radians; the measuring run turns it.
    float GetCameraYaw() const
    {
        return m_camera.flYaw;
    }

    void SetCameraYaw(float flYaw)
    {
        m_camera.flYaw = flYaw;
    }

    // Its position is that of the eyes.
    const SFlyCamera& GetCamera() const
    {
        return m_camera;
    }

    // Puts the camera there at once, in radians; walking ends.
    void PlaceCamera(const SVector3& position, float flYaw, float flPitch);

    // Switches between flying and walking. Walking starts on the ground below
    // the camera and needs the surface of the terrain.
    void ToggleWalking();

    // Whether the level has a surface of the terrain to show.
    bool HasSurface() const
    {
        return m_worldRenderer.GetWorld().HasSurface();
    }

    // Settings of the view, for the window title.
    std::string GetTitle() const;

    SViewAbilities GetAbilities() const
    {
        return m_worldRenderer.GetAbilities();
    }

    // Selects what lies at a point of the view, with flX from -1 at the left
    // to 1 at the right and flY from -1 at the bottom to 1 at the top;
    // flAspect is the width of the view by its height.
    void SelectAt(float flX, float flY, float flAspect);

    // Selects the placement at uPlacement of the level structure, also one
    // without a model to draw.
    void SelectPlacement(std::size_t uPlacement);

    // Selects nothing; returns false if nothing was selected.
    bool ClearSelection();

    // Position of the selected placement in the level structure.
    std::optional<std::size_t> GetSelectedPlacement() const
    {
        return m_selectedPlacement;
    }

    // Turns the camera towards the selection and flies it there, for a large
    // trigger volume into its middle; walking ends. Does nothing if the selection is not drawn.
    void FlyToSelection();

    // Where the selection lies in a view of the aspect flAspect; nothing
    // without one that is drawn.
    std::optional<SViewCircle> GetSelectionCircle(float flAspect) const;

    // Lines from the selected trigger to the placements it names and from the
    // triggers that name the selection to it, in a view of the aspect
    // flAspect.
    std::vector<SViewLine> GetTriggerLines(float flAspect) const;

    // Where the selected trigger reacts; nullptr unless a location trigger is
    // selected.
    const STriggerVolume* GetSelectedVolume() const;

    // Whether the selected trigger notices the player, with the camera as the
    // eyes, and the meters until that changes.
    struct SEdge
    {
        bool bInside = false;
        float flDistance = 0.0F;
        // Measured from the body of the player, not from a point of it.
        bool bWholeBody = false;
    };

    // Nothing unless a location trigger is selected.
    std::optional<SEdge> GetSelectedEdge() const;

    const CWorld& GetWorld() const
    {
        return m_worldRenderer.GetWorld();
    }

    const toolkit::SLevelTriggers& GetTriggers() const
    {
        return m_triggers;
    }

    // The open level file, nullptr before Load.
    const formats::CContainer* GetContainer() const
    {
        return m_container ? &*m_container : nullptr;
    }

    // nullptr if it could not be read.
    const toolkit::SLevelStructure* GetStructure() const
    {
        return m_structure ? &*m_structure : nullptr;
    }

    // The placements in the order of the level structure; empty without it.
    const std::vector<SPlacementRow>& GetPlacementRows() const
    {
        return m_vecPlacementRows;
    }

    // Their names in order, each once.
    const std::vector<std::string>& GetPlacementNames() const
    {
        return m_vecPlacementNames;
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
    // The keys that switch the view, apart from the camera.
    void SwitchView(const CInput& input);
    void StopWalking();
    // Hands the settings to the renderer and the camera.
    void ApplySettings();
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
    // Moves the camera for one step, flying or with the player.
    void MoveCamera(const CInput& input, float flSeconds);

    SViewSettings& m_viewSettings;
    const SCameraSettings& m_cameraSettings;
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
    std::vector<std::string> m_vecPlacementNames;
    CCameraFlight m_flight;
    std::optional<toolkit::SEntryDetails> m_selectedDetails;
    // Seconds since loading, moves the clouds.
    float m_flTime = 0.0F;
};

} // namespace amber
