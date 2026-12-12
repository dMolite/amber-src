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
#include "toolkit/textures.hpp"
#include "viewer/camera.hpp"
#include "viewer/level_scene.hpp"

#include <memory>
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
    void DrawView();
    // Turns the camera while the view is dragged and flies with the keys while
    // the mouse is over the view.
    void MoveCamera();
    void RenderScene() const;

    const formats::CContainer* m_pContainer = nullptr;
    std::string m_strPath;
    std::string m_strName;
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    std::string m_strHint;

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
};

} // namespace amber::explorer
