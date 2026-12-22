/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    model_viewer.cpp
 * Purpose: Loading of the models, camera control and drawing.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/model_viewer.hpp"

#include "core/frame_timer.hpp"
#include "core/log.hpp"
#include "formats/text.hpp"
#include "input/input.hpp"
#include "math/matrix.hpp"
#include "render/model_surfaces.hpp"
#include "render/render_state.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace amber
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.005F; // radians per pixel
constexpr float TURN_SPEED = 0.5F;          // radians per second
constexpr float ZOOM_PER_STEP = 0.02F;

using formats::ToLower;

} // namespace

bool CModelViewer::Load(const std::string& strPath, const std::string& strObject)
{
    auto level = LoadLevel(strPath, m_upTextures);
    if (!level || !m_renderer.Create())
    {
        return false;
    }
    m_level = std::move(*level);
    const std::vector<SLevelModel>& vecModels = m_level.vecModels;

    std::size_t uStart = 0;
    if (!strObject.empty())
    {
        const std::string strWanted = ToLower(strObject);
        // A name that matches completely wins over one that only contains it.
        auto it = std::find_if(vecModels.begin(), vecModels.end(), [&strObject](const SLevelModel& model)
                               { return formats::EqualsIgnoringCase(model.strName, strObject); });
        if (it == vecModels.end())
        {
            it = std::find_if(vecModels.begin(), vecModels.end(), [&strWanted](const SLevelModel& model)
                              { return ToLower(model.strName).find(strWanted) != std::string::npos; });
        }
        if (it != vecModels.end())
        {
            uStart = static_cast<std::size_t>(it - vecModels.begin());
        }
        else
        {
            LogWarning("No model name contains '{}'", strObject);
        }
    }
    Select(uStart);
    return true;
}

ERenderStyle CModelViewer::GetStyle() const
{
    return LimitView(m_viewSettings, GetAbilities()).eStyle;
}

SViewAbilities CModelViewer::GetAbilities() const
{
    return {.bTextures = m_upTextures && m_upTextures->finder, .bTerrain = false, .bSurface = false};
}

void CModelViewer::Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY)
{
    const std::size_t uCount = m_level.vecModels.size();
    if (input.WasPressed(EAction::NEXT_ITEM))
    {
        Select((m_uCurrent + 1) % uCount);
    }
    if (input.WasPressed(EAction::PREVIOUS_ITEM))
    {
        Select((m_uCurrent + uCount - 1) % uCount);
    }
    if (input.WasPressed(EAction::JUMP))
    {
        m_bWireframe = !m_bWireframe;
    }
    if (input.WasPressed(EAction::TOGGLE_TEXTURES))
    {
        m_viewSettings.eStyle = GetStyle() == ERenderStyle::FLAT ? ERenderStyle::TEXTURED : ERenderStyle::FLAT;
    }
    if (input.WasPressed(EAction::TOGGLE_RELIEF))
    {
        m_viewSettings.bRelief = !m_viewSettings.bRelief;
    }

    m_camera.BeginStep();
    if (bMouseCaptured)
    {
        const SMouseTurn turn = GetMouseTurn(m_cameraSettings, flMouseX, flMouseY, MOUSE_SENSITIVITY);
        m_camera.Turn(turn.flYaw, -turn.flPitch);
    }
    else
    {
        m_camera.Turn(TURN_SPEED * static_cast<float>(CFrameTimer::TICK_SECONDS), 0.0F);
    }

    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    m_camera.Zoom(1.0F - (flMoveY * ZOOM_PER_STEP));
}

SDrawCounts CModelViewer::Render(int iWidth, int iHeight, double dAlpha) const
{
    ClearPicture(iWidth, iHeight, {0.08F, 0.08F, 0.10F});
    if (iWidth <= 0 || iHeight <= 0)
    {
        return {};
    }

    // Between the last two steps, so that the rotation is smooth.
    const float flAspect = static_cast<float>(iWidth) / static_cast<float>(iHeight);
    const SOrbitView view = m_camera.GetView(m_bounds, flAspect, static_cast<float>(dAlpha));
    return m_renderer.Draw(view.viewProjection, view.light, GetStyle(), m_bWireframe, {}, m_viewSettings.bRelief);
}

std::string CModelViewer::GetTitle() const
{
    const SLevelModel& model = m_level.vecModels[m_uCurrent];
    std::string strNote;
    if (!model.bHasMapping)
    {
        strNote = " - no material";
    }
    else if (GetStyle() == ERenderStyle::TEXTURED && m_uMissingTextures != 0)
    {
        strNote = std::format(" - {} textures not shown", m_uMissingTextures);
    }
    return std::format("Amber Render - {} ({}/{}) - {}{}{}", model.strName, m_uCurrent + 1, m_level.vecModels.size(),
                       GetStyle() == ERenderStyle::FLAT ? "flat shaded" : "textured",
                       m_viewSettings.bRelief ? "" : " - relief off", strNote);
}

void CModelViewer::Select(std::size_t uModel)
{
    m_uCurrent = uModel;
    const SLevelModel& model = m_level.vecModels[uModel];
    m_bounds = ComputeBounds(model.mesh.vecVertices);

    // Only the shown model and its textures are kept in the renderer.
    m_renderer.Clear();
    CTextureCache textures(m_renderer, m_upTextures.get());
    m_renderer.SetInstances(m_renderer.AddModel(model.mesh, MakeSurfaces(model, textures)), {IDENTITY});
    m_uMissingTextures = textures.GetMissingCount();
    LogInfo("Model {}: '{}', {} triangles, {} textures, {} not shown", uModel + 1, model.strName,
            model.mesh.vecVertices.size() / 3, textures.GetTextureCount(), m_uMissingTextures);
}

} // namespace amber
