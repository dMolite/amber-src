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

#include "render/mesh_renderer.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace amber
{

class CInput;

// Needs the OpenGL context from Load until destruction.
class CModelViewer
{
public:
    // Reads all models of a .grf file (UTF-8 path). If strObject is not
    // empty, the object with this name, or else the first one whose name
    // contains it, is shown first (ignoring case). Returns false and logs the reason.
    bool Load(const std::string& strPath, const std::string& strObject);

    // One simulation step. Mouse movement rotates while the mouse is captured,
    // otherwise the model turns by itself.
    void Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY);

    void Render(int iWidth, int iHeight, double dAlpha) const;

    // Name and position of the shown model, for the window title.
    std::string GetTitle() const;

private:
    struct SModel
    {
        std::string strName;
        std::vector<SMeshVertex> vecTriangles;
        bool bHasMapping;
    };

    void Select(std::size_t uModel);

    CMeshRenderer m_renderer;
    std::vector<SModel> m_vecModels;
    std::size_t m_uCurrent = 0;
    SBounds m_bounds{};

    // Starts at an angle, many models would otherwise be seen end-on.
    float m_flYaw = 1.1F;
    float m_flPreviousYaw = 1.1F;
    float m_flPitch = 0.35F;
    // Camera distance in radii of the model.
    float m_flDistance = 3.0F;
    bool m_bWireframe = false;
};

} // namespace amber
