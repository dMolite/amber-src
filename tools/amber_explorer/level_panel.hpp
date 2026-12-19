/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_panel.hpp
 * Purpose: The Level panel of the explorer: all placements of the open level
 *          with its terrain, fog and sky, seen through a freely flying camera.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "loader.hpp"
#include "render/framebuffer.hpp"
#include "render/world_renderer.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/textures.hpp"
#include "ui/theme.hpp"
#include "world/camera.hpp"

#include <imgui.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

namespace amber::explorer
{

// A change of the selection made in the Level view.
struct SViewSelection
{
    // The placement chosen, as a position in
    // toolkit::SLevelStructure::vecPlacements; nothing when the selection was
    // cleared.
    std::optional<std::size_t> placement;
};

// Needs the OpenGL context from the first Draw that loads a level until Reset.
class CLevelPanel
{
public:
    // The open .grf file at strPath (UTF-8) and its textures, which may be
    // nullptr; both must stay valid until the next call. Without a container
    // strHint tells why there is nothing to show. Forgets the scene; it is
    // loaded again when the panel is drawn. A loading task for the level before
    // is ignored when it ends.
    void SetLevel(const formats::CContainer* pContainer, const std::string& strPath,
                  const toolkit::SLevelTextures* pTextures, const std::string& strHint);

    // The placements of the open level, for the names of the selection, and
    // its triggers, for the lines from a trigger to what it names; nullptr if
    // they cannot be read. Both must stay valid until the next call.
    void SetStructure(const toolkit::SLevelStructure* pStructure, const toolkit::SLevelTriggers* pTriggers);

    // Highlights the placement at uPlacement of toolkit::SLevelStructure::
    // vecPlacements, chosen elsewhere; nothing clears the highlight. Only a
    // change is applied, so that a click in the view stays selected. Kept
    // until the scene is loaded.
    void SetSelectedPlacement(std::optional<std::size_t> uPlacement);

    // Flies the camera to the selection. Before the scene is loaded the
    // camera starts there instead.
    void FlyToSelection();

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // Loads the level with loader the first time the panel is seen. Returns
    // a change of the selection: a click in the view chooses what lies under
    // the mouse, a click on nothing and Esc clear it.
    std::optional<SViewSelection> Draw(const char* szName, bool* pOpen, CLoader& loader);

    // The colors of hidden objects, triggers and the selection, of the lines
    // between triggers and what they name and of the sound symbols; also for
    // what is shown.
    void SetColors(const SWorldColors& colors, const ImVec4& linkColor, const ImVec4& soundColor);

    // The picture of the sound symbols, 0 to draw a simple one; it must stay
    // valid while it is set.
    void SetSoundPicture(ImTextureID picture)
    {
        m_soundPicture = picture;
    }

    // flMouseFactor times the usual turn per pixel, bInvertY turns the
    // mouse up to look down; meters per second and the vertical field of
    // view in radians of the camera.
    void SetCameraSettings(float flMouseFactor, bool bInvertY, float flFlySpeed, float flVerticalFov);

    // Frees the OpenGL objects; call before the context goes away.
    void Reset();

private:
    // Prepares the scene on the thread of loader and uploads it on the main
    // thread; logs the reason if it cannot.
    void StartLoading(CLoader& loader);
    void DrawHeader() const;
    // Style, helper objects, terrain, atmosphere and relief of the scene.
    void DrawToolbar();
    // Returns a change of the selection, as Draw does.
    std::optional<SViewSelection> DrawView();
    // Selects nothing in the scene; returns false if nothing was selected.
    bool ClearSelection();
    // The placement under the mouse at the click in the view at min of size;
    // a position in toolkit::SLevelStructure::vecPlacements.
    std::optional<std::size_t> Pick(const ImVec2& min, const ImVec2& size);
    void ToggleHidden();
    void ToggleTriggers();
    void NextBoxes();
    // The name of the placement at uPlacement of the scene, with its class.
    std::string NamePlacement(std::size_t uPlacement) const;
    // The same for the placement at uPlacement of the level structure;
    // strModel names it without the structure.
    std::string NameStructurePlacement(std::size_t uPlacement, const std::string& strModel) const;
    // Highlights m_wanted in the scene.
    void ApplySelection();
    // Gives a new scene the settings the toolbar chose for the scene before.
    void ApplySettings();
    // Turns the camera while the view is dragged and flies with the keys while
    // the mouse is over the view.
    void MoveCamera();
    void RenderScene() const;
    // A ring around the selection in the view at min of size, or an arrow to
    // it while it is out of view.
    void DrawSelectionMarker(const ImVec2& min, const ImVec2& size) const;
    // Lines from the selected trigger to the placements it names, and from
    // the triggers that name the selection to it.
    void DrawTriggerLinks(const ImVec2& min, const ImVec2& size) const;
    // A loudspeaker at each trigger that plays a sound; the names of its
    // sounds under the mouse. Notes the trigger under the mouse in
    // m_pointedSound.
    void DrawSoundSymbols(const ImVec2& min, const ImVec2& size);
    // Selects the trigger of the loudspeaker m_pointedSound.
    void SelectPointedSound();

    const formats::CContainer* m_pContainer = nullptr;
    std::string m_strPath;
    std::string m_strName;
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    std::string m_strHint;
    const toolkit::SLevelStructure* m_pStructure = nullptr;
    const toolkit::SLevelTriggers* m_pTriggers = nullptr;
    SWorldColors m_colors;
    ImVec4 m_linkColor = ui::palette::TRIGGER;
    ImVec4 m_soundColor = ui::palette::SOUND;
    ImTextureID m_soundPicture = 0;
    // The trigger whose loudspeaker was under the mouse in the frame before,
    // as a position in toolkit::SLevelStructure::vecPlacements; a click
    // selects it instead of what lies behind it.
    std::optional<std::size_t> m_pointedSound;

    // Nothing until the level is loaded.
    std::unique_ptr<CWorldRenderer> m_upWorldRenderer;
    // The renderer of the scene before, for the next one.
    std::unique_ptr<CSceneRenderer> m_upRenderer;
    // While a loading task of the panel runs.
    bool m_bLoading = false;
    // Set when loading failed or was canceled, so that it is not tried again
    // in every frame.
    bool m_bFailed = false;
    bool m_bCanceled = false;
    // Counts the calls of SetLevel; a task that began before the last one
    // is ignored.
    std::size_t m_uGeneration = 0;
    CFramebuffer m_framebuffer;

    // The placement chosen elsewhere, a position in the level structure.
    std::optional<std::size_t> m_wanted;
    // Set when m_wanted has no model in the scene, for the header.
    bool m_bWantedNotDrawn = false;

    SFlyCamera m_camera;
    float m_flMouseFactor = 1.0F;
    bool m_bInvertY = false;
    float m_flFlySpeed = SFlyCamera::MOVE_SPEED;
    float m_flVerticalFov = SFlyCamera::VERTICAL_FOV;
    CCameraFlight m_flight;
    // FlyToSelection was called before the scene was loaded.
    bool m_bFlyPending = false;
    // The camera stays where it was when the same level is loaded again, for
    // example with other textures.
    bool m_bKeepCamera = false;
    // Seconds the panel has been drawn, moves the clouds.
    float m_flTime = 0.0F;

    // What the toolbar chose; kept for the scene of the next level.
    struct SSettings
    {
        ERenderStyle eStyle = ERenderStyle::TEXTURED;
        bool bShowHidden = false;
        bool bShowTriggers = false;
        ETerrainView eTerrainView = ETerrainView::SURFACE;
        bool bAtmosphere = true;
        bool bRelief = true;
        bool bShowSounds = true;
        EBoxView eBoxView = EBoxView::OFF;
    };
    std::optional<SSettings> m_settings;
};

} // namespace amber::explorer
