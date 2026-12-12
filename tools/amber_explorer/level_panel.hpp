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
#include "toolkit/level_structure.hpp"
#include "toolkit/textures.hpp"
#include "viewer/camera.hpp"
#include "viewer/level_scene.hpp"

#include <imgui.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

namespace amber::explorer
{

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

    // The placements of the open level, for the names under the crosshair;
    // nullptr if they cannot be read. Must stay valid until the next call.
    void SetStructure(const toolkit::SLevelStructure* pStructure);

    // Draws the panel as window szName; pOpen is cleared by its close button.
    // Loads the level with loader the first time the panel is seen.
    void Draw(const char* szName, bool* pOpen, CLoader& loader);

    // Frees the OpenGL objects; call before the context goes away.
    void Reset();

private:
    // Prepares the scene on the thread of loader and uploads it on the main
    // thread; logs the reason if it cannot.
    void StartLoading(CLoader& loader);
    void DrawHeader() const;
    // Style, helper objects, terrain, atmosphere and relief of the scene.
    void DrawToolbar();
    void DrawView();
    // Marks the middle of the view and names what it meets.
    void DrawCrosshair(const ImVec2& min, const ImVec2& size);
    // Finds what the middle of the view meets, if the camera moved or the
    // scene changed since the last time.
    void UpdateAim();
    // The name of the placement at uPlacement of the scene, with its class.
    std::string NamePlacement(std::size_t uPlacement) const;
    // Gives a new scene the settings the toolbar chose for the scene before.
    void ApplySettings();
    // Turns the camera while the view is dragged and flies with the keys while
    // the mouse is over the view.
    void MoveCamera();
    void RenderScene() const;

    const formats::CContainer* m_pContainer = nullptr;
    std::string m_strPath;
    std::string m_strName;
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    std::string m_strHint;
    const toolkit::SLevelStructure* m_pStructure = nullptr;

    // Nothing until the level is loaded.
    std::unique_ptr<CLevelScene> m_upScene;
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

    SFlyCamera m_camera;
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
        ETerrainView eTerrainView = ETerrainView::SURFACE;
        bool bAtmosphere = true;
        bool bRelief = true;
    };
    std::optional<SSettings> m_settings;

    // The text under the crosshair and the camera it was found for; empty
    // if the middle of the view meets nothing.
    std::string m_strAim;
    bool m_bAimValid = false;
    SVector3 m_aimPosition;
    SVector3 m_aimDirection;
};

} // namespace amber::explorer
