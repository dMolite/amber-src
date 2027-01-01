/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    model_panel.hpp
 * Purpose: The Model panel of the explorer: the model of one object of the
 *          level, textured or flat, turned with the mouse.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "render/framebuffer.hpp"
#include "render/scene_renderer.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/textures.hpp"
#include "world/camera.hpp"
#include "world/mesh_data.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace amber::explorer
{

// Needs the OpenGL context from the first Show until Reset.
class CModelPanel
{
public:
    // Both must stay valid until the next call; nullptr when no file is open or
    // it has no textures. Forgets the model shown.
    void SetLevel(const formats::CContainer* pContainer, const toolkit::SLevelTextures* pTextures);

    // Tells which objects are copies of others and get their textures. Must stay
    // valid until the next call; nullptr if it is not known. Forgets the model
    // shown.
    void SetStructure(const toolkit::SLevelStructure* pStructure);

    // Shows the model of the object that the entry at this position in the
    // directory belongs to, see toolkit::FindModelObject. Returns false and
    // keeps the model shown if there is no such object.
    bool Show(std::size_t uEntry);

    // True while a model is shown.
    bool HasModel() const
    {
        return m_uTriangles != 0;
    }

    // Draws the panel as window szName; pOpen is cleared by its close button.
    void Draw(const char* szName, bool* pOpen);

    // Frees the OpenGL objects; call before the context goes away.
    void Reset();

    // Only those of the mouse count here.
    void SetCameraSettings(const SCameraSettings& settings)
    {
        m_cameraSettings = settings;
    }

private:
    void ForgetModel();
    void DrawHeader() const;
    void DrawToolbar();
    void DrawView();
    // Turns the camera while the view is dragged, zooms by the mouse wheel.
    void MoveCamera();
    void RenderModel() const;

    const formats::CContainer* m_pContainer = nullptr;
    const toolkit::SLevelTextures* m_pTextures = nullptr;
    const toolkit::SLevelStructure* m_pStructure = nullptr;
    // Made on the first Show, so that the panel needs no OpenGL before.
    std::unique_ptr<CSceneRenderer> m_upRenderer;
    CFramebuffer m_framebuffer;

    // The object shown and its model; m_uTriangles is 0 while there is none.
    std::optional<std::uint32_t> m_uObjectId;
    std::string m_strName;
    std::string m_strError;
    // The model the textures come from, empty if they are its own.
    std::string m_strTemplate;
    std::size_t m_uTriangles = 0;
    std::size_t m_uTextures = 0;
    // Textures that materials name but which could not be shown.
    std::size_t m_uMissingTextures = 0;
    bool m_bHasMapping = false;
    SBounds m_bounds{};

    ERenderStyle m_eStyle = ERenderStyle::TEXTURED;
    bool m_bWireframe = false;
    bool m_bRelief = true;
    COrbitCamera m_camera;
    SCameraSettings m_cameraSettings;
};

} // namespace amber::explorer
