/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    model_viewer.hpp
 * Purpose: Development view that shows the models of one level file with an
 *          orbit camera.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/scene_renderer.hpp"
#include "render/view_settings.hpp"
#include "world/camera.hpp"
#include "world/level.hpp"

#include <cstddef>
#include <memory>
#include <string>

namespace amber
{

class CInput;

// Needs the OpenGL context from Load until destruction.
class CModelViewer
{
public:
    // Both must outlive the viewer. Of the first the style and the relief count
    // here, of the second the mouse; keys change them.
    CModelViewer(SViewSettings& viewSettings, const SCameraSettings& cameraSettings)
        : m_viewSettings(viewSettings), m_cameraSettings(cameraSettings)
    {
    }

    // Reads all models of a .grf file (UTF-8 path) and the textures beside it.
    // If strObject is not empty, the object with this name, or else the first one
    // whose name contains it, is shown first (ignoring case). Returns false and
    // logs the reason; missing textures are no failure.
    bool Load(const std::string& strPath, const std::string& strObject);

    // One simulation step. Mouse movement rotates while the mouse is captured,
    // otherwise the model turns by itself.
    void Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY);

    // Returns what was drawn.
    SDrawCounts Render(int iWidth, int iHeight, double dAlpha) const;

    // Name and position of the shown model, for the window title.
    std::string GetTitle() const;

    // The models stand alone, without the terrain of their level.
    SViewAbilities GetAbilities() const;

private:
    void Select(std::size_t uModel);
    // Flat without texture files, whatever the settings ask for.
    ERenderStyle GetStyle() const;

    SViewSettings& m_viewSettings;
    const SCameraSettings& m_cameraSettings;

    CSceneRenderer m_renderer;
    // Nothing if the level has no texture files.
    std::unique_ptr<toolkit::SLevelTextures> m_upTextures;
    SLevel m_level;
    std::size_t m_uCurrent = 0;
    SBounds m_bounds{};
    // Slots of the shown model whose texture could not be shown.
    std::size_t m_uMissingTextures = 0;

    COrbitCamera m_camera;
    bool m_bWireframe = false;
};

} // namespace amber
