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
#include "input/input.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace amber
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.005F; // radians per pixel
constexpr float TURN_SPEED = 0.5F;          // radians per second
constexpr float MAX_PITCH = 1.5F;           // just short of straight up
constexpr float ZOOM_PER_STEP = 0.02F;
constexpr float MIN_DISTANCE = 1.2F;
constexpr float MAX_DISTANCE = 20.0F;
constexpr float VERTICAL_FOV = 0.8F;

std::string ToLower(std::string strText)
{
    std::transform(strText.begin(), strText.end(), strText.begin(),
                   [](unsigned char uCharacter) { return static_cast<char>(std::tolower(uCharacter)); });
    return strText;
}

} // namespace

bool CModelViewer::Load(const std::string& strPath, const std::string& strObject)
{
    // A failure is not fatal and is logged there.
    m_textures.Load(strPath);
    auto level = LoadLevel(strPath, m_textures);
    if (!level || !m_renderer.Create())
    {
        return false;
    }
    // Without textures the models are shown flat shaded.
    if (!m_textures.IsUsable())
    {
        m_eStyle = ERenderStyle::FLAT;
    }
    m_level = std::move(*level);
    const std::vector<SLevelModel>& vecModels = m_level.vecModels;

    std::size_t uStart = 0;
    if (!strObject.empty())
    {
        const std::string strWanted = ToLower(strObject);
        // A name that matches completely wins over one that only contains it.
        auto it = std::find_if(vecModels.begin(), vecModels.end(),
                               [&strWanted](const SLevelModel& model) { return ToLower(model.strName) == strWanted; });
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

bool CModelViewer::Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY)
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
        m_eStyle = m_eStyle == ERenderStyle::FLAT ? ERenderStyle::TEXTURED : ERenderStyle::FLAT;
    }
    if (input.WasPressed(EAction::TOGGLE_RELIEF))
    {
        m_bRelief = !m_bRelief;
    }

    m_flPreviousYaw = m_flYaw;
    if (bMouseCaptured)
    {
        m_flYaw -= flMouseX * MOUSE_SENSITIVITY;
        m_flPitch = std::clamp(m_flPitch + flMouseY * MOUSE_SENSITIVITY, -MAX_PITCH, MAX_PITCH);
    }
    else
    {
        m_flYaw += TURN_SPEED * static_cast<float>(CFrameTimer::TICK_SECONDS);
    }

    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    m_flDistance = std::clamp(m_flDistance * (1.0F - flMoveY * ZOOM_PER_STEP), MIN_DISTANCE, MAX_DISTANCE);

    return input.WasPressed(EAction::NEXT_ITEM) || input.WasPressed(EAction::PREVIOUS_ITEM) ||
           input.WasPressed(EAction::TOGGLE_TEXTURES) || input.WasPressed(EAction::TOGGLE_RELIEF);
}

void CModelViewer::Render(int iWidth, int iHeight, double dAlpha) const
{
    gl::Viewport(0, 0, iWidth, iHeight);
    gl::ClearColor(0.08F, 0.08F, 0.10F, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (iWidth <= 0 || iHeight <= 0)
    {
        return;
    }

    // Between the last two steps, so that the rotation is smooth.
    const float flYaw = std::lerp(m_flPreviousYaw, m_flYaw, static_cast<float>(dAlpha));
    const float flRadius = std::max(m_bounds.flRadius, 0.001F);
    const float flDistance = m_flDistance * flRadius;

    // Z is taken as up, which makes the models stand upright.
    const SVector3 toCamera = {std::cos(m_flPitch) * std::sin(flYaw), -std::cos(m_flPitch) * std::cos(flYaw),
                               std::sin(m_flPitch)};
    const SVector3 eye = m_bounds.center + toCamera * flDistance;

    const SMatrix4 view = LookAt(eye, m_bounds.center, {0.0F, 0.0F, 1.0F});
    const float flAspect = static_cast<float>(iWidth) / static_cast<float>(iHeight);
    const SMatrix4 projection = Perspective(VERTICAL_FOV, flAspect, flRadius * 0.05F, flDistance + flRadius * 4.0F);

    // The light shines from slightly above the camera.
    const SVector3 light = Normalize(toCamera + SVector3{0.0F, 0.0F, 0.5F});
    m_renderer.Draw(Multiply(projection, view), light, m_eStyle, m_bWireframe, {}, m_bRelief);
}

std::string CModelViewer::GetTitle() const
{
    const SLevelModel& model = m_level.vecModels[m_uCurrent];
    std::string strNote;
    if (!model.bHasMapping)
    {
        strNote = " - no material";
    }
    else if (m_eStyle == ERenderStyle::TEXTURED && m_uMissingTextures != 0)
    {
        strNote = std::format(" - {} textures not shown", m_uMissingTextures);
    }
    return std::format("Amber Render - {} ({}/{}) - {}{}{}", model.strName, m_uCurrent + 1, m_level.vecModels.size(),
                       m_eStyle == ERenderStyle::FLAT ? "flat shaded" : "textured", m_bRelief ? "" : " - relief off",
                       strNote);
}

void CModelViewer::Select(std::size_t uModel)
{
    m_uCurrent = uModel;
    const SLevelModel& model = m_level.vecModels[uModel];
    m_bounds = ComputeBounds(model.mesh.vecVertices);

    // Only the shown model and its textures are kept in the renderer.
    m_renderer.Clear();
    CLevelUploader uploader(m_renderer, m_textures);
    SMatrix4 identity;
    identity.flValues = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                         0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    m_renderer.SetInstances(uploader.Add(model), {identity});
    m_uMissingTextures = uploader.GetMissingCount();
    LogInfo("Model {}: '{}', {} triangles, {} textures, {} not shown", uModel + 1, model.strName,
            model.mesh.vecVertices.size() / 3, uploader.GetTextureCount(), m_uMissingTextures);
}

} // namespace amber
