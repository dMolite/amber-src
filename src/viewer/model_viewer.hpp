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
#include "viewer/level_textures.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

class CInput;

// Needs the OpenGL context from Load until destruction.
class CModelViewer
{
public:
    // Reads all models of a .grf file (UTF-8 path) and the textures beside it.
    // If strObject is not empty, the object with this name, or else the first one
    // whose name contains it, is shown first (ignoring case). Returns false and
    // logs the reason; missing textures are no failure.
    bool Load(const std::string& strPath, const std::string& strObject);

    // One simulation step. Mouse movement rotates while the mouse is captured,
    // otherwise the model turns by itself.
    void Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY);

    void Render(int iWidth, int iHeight, double dAlpha) const;

    // Name and position of the shown model, for the window title.
    std::string GetTitle() const;

    // One material slot of a model.
    struct SSlot
    {
        // Colour of the material, channels 0 to 1.
        SVector3 colour;
        // Empty if the slot has no texture or it was not found.
        std::optional<std::uint32_t> uTextureId;
        // True if the material names a texture.
        bool bNamesTexture;
    };

    struct SModel
    {
        std::string strName;
        SMesh mesh;
        // Empty without a material.
        std::vector<SSlot> vecSlots;
        bool bHasMapping;
    };

private:
    void Select(std::size_t uModel);

    CMeshRenderer m_renderer;
    CLevelTextures m_textures;
    std::vector<SModel> m_vecModels;
    std::size_t m_uCurrent = 0;
    SBounds m_bounds{};
    // Slots of the shown model whose texture could not be shown.
    std::size_t m_uMissingTextures = 0;
    ERenderStyle m_eStyle = ERenderStyle::TEXTURED;

    // Starts at an angle, many models would otherwise be seen end-on.
    float m_flYaw = 1.1F;
    float m_flPreviousYaw = 1.1F;
    float m_flPitch = 0.35F;
    // Camera distance in radii of the model.
    float m_flDistance = 3.0F;
    bool m_bWireframe = false;
};

} // namespace amber
