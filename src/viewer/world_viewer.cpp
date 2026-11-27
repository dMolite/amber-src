/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_viewer.cpp
 * Purpose: Placing the models, flying the camera and drawing the level.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/world_viewer.hpp"

#include "core/frame_timer.hpp"
#include "core/log.hpp"
#include "input/input.hpp"
#include "math/placement.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace amber
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.003F; // radians per pixel
constexpr float STICK_TURN_SPEED = 2.0F;    // radians per second
constexpr float MOVE_SPEED = 15.0F;         // units per second
constexpr float FAST_FACTOR = 8.0F;
constexpr float MAX_PITCH = 1.5F; // just short of straight up
constexpr float VERTICAL_FOV = 1.0F;
constexpr float NEAR_PLANE = 0.3F;
constexpr float FAR_PLANE = 12000.0F;
// Distance of the camera from an object it starts at, in sizes of that object.
constexpr float START_DISTANCE = 4.0F;

std::string ToLower(std::string strText)
{
    std::transform(strText.begin(), strText.end(), strText.begin(),
                   [](unsigned char uCharacter) { return static_cast<char>(std::tolower(uCharacter)); });
    return strText;
}

// The middle value, which single placements far away do not move.
float Median(std::vector<float> vecValues)
{
    const auto middle = vecValues.begin() + static_cast<std::ptrdiff_t>(vecValues.size() / 2);
    std::nth_element(vecValues.begin(), middle, vecValues.end());
    return *middle;
}

} // namespace

bool CWorldViewer::Load(const std::string& strPath, const std::string& strObject)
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
    if (m_level.vecPlacements.empty())
    {
        LogError("'{}' has no placements", strPath);
        return false;
    }

    CLevelUploader uploader(m_renderer, m_textures);
    m_vecRendererModels.clear();
    for (const SLevelModel& model : m_level.vecModels)
    {
        m_vecRendererModels.push_back(uploader.Add(model));
    }
    LogInfo("World viewer: {} textures, {} material slots without their texture", uploader.GetTextureCount(),
            uploader.GetMissingCount());

    UpdateInstances();
    PlaceCamera(strObject);
    return true;
}

bool CWorldViewer::Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY)
{
    bool bTitleChanged = false;
    const std::size_t uCount = ROTATION_CONVENTIONS.size();
    if (input.WasPressed(EAction::NEXT_ITEM) || input.WasPressed(EAction::PREVIOUS_ITEM))
    {
        const std::size_t uStep = input.WasPressed(EAction::NEXT_ITEM) ? 1 : uCount - 1;
        m_uConvention = (m_uConvention + uStep) % uCount;
        UpdateInstances();
        bTitleChanged = true;
        LogInfo("Rotation order: {}", ROTATION_CONVENTIONS[m_uConvention].szName);
    }
    if (input.WasPressed(EAction::TOGGLE_HIDDEN))
    {
        m_bShowHidden = !m_bShowHidden;
        UpdateInstances();
        bTitleChanged = true;
    }
    if (input.WasPressed(EAction::TOGGLE_TEXTURES))
    {
        m_eStyle = m_eStyle == ERenderStyle::FLAT ? ERenderStyle::TEXTURED : ERenderStyle::FLAT;
        bTitleChanged = true;
    }

    const auto flStep = static_cast<float>(CFrameTimer::TICK_SECONDS);
    float flLookX = 0.0F;
    float flLookY = 0.0F;
    input.GetLookAxis(flLookX, flLookY);
    m_flYaw -= flLookX * STICK_TURN_SPEED * flStep;
    m_flPitch += flLookY * STICK_TURN_SPEED * flStep;
    if (bMouseCaptured)
    {
        m_flYaw -= flMouseX * MOUSE_SENSITIVITY;
        m_flPitch -= flMouseY * MOUSE_SENSITIVITY;
    }
    m_flPitch = std::clamp(m_flPitch, -MAX_PITCH, MAX_PITCH);

    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    const float flUp = (input.IsDown(EAction::JUMP) ? 1.0F : 0.0F) - (input.IsDown(EAction::MOVE_DOWN) ? 1.0F : 0.0F);
    const float flDistance = MOVE_SPEED * flStep * (input.IsDown(EAction::FAST) ? FAST_FACTOR : 1.0F);
    const SVector3 right = {std::cos(m_flYaw), std::sin(m_flYaw), 0.0F};

    m_previousPosition = m_position;
    m_position = m_position + GetForward() * (flMoveY * flDistance) + right * (flMoveX * flDistance) +
                 SVector3{0.0F, 0.0F, flUp * flDistance};
    return bTitleChanged;
}

void CWorldViewer::Render(int iWidth, int iHeight, double dAlpha) const
{
    gl::Viewport(0, 0, iWidth, iHeight);
    gl::ClearColor(0.45F, 0.55F, 0.65F, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (iWidth <= 0 || iHeight <= 0)
    {
        return;
    }

    // Between the last two steps, so that the movement is smooth.
    const auto flAlpha = static_cast<float>(dAlpha);
    const SVector3 eye = m_previousPosition + (m_position - m_previousPosition) * flAlpha;
    const SMatrix4 view = LookAt(eye, eye + GetForward(), {0.0F, 0.0F, 1.0F});
    const float flAspect = static_cast<float>(iWidth) / static_cast<float>(iHeight);
    const SMatrix4 projection = Perspective(VERTICAL_FOV, flAspect, NEAR_PLANE, FAR_PLANE);

    // A fixed sun.
    const SVector3 light = Normalize({0.4F, 0.3F, 0.85F});
    m_renderer.Draw(Multiply(projection, view), light, m_eStyle, false);
}

std::string CWorldViewer::GetTitle() const
{
    return std::format("Amber Render - {} placements - rotation {} ({}/{}) - {}{}", m_uShownPlacements,
                       ROTATION_CONVENTIONS[m_uConvention].szName, m_uConvention + 1, ROTATION_CONVENTIONS.size(),
                       m_eStyle == ERenderStyle::FLAT ? "flat shaded" : "textured",
                       m_bShowHidden ? " - with hidden objects" : "");
}

void CWorldViewer::UpdateInstances()
{
    std::vector<std::vector<SMatrix4>> vecTransforms(m_level.vecModels.size());
    m_uShownPlacements = 0;
    for (const SLevelPlacement& placement : m_level.vecPlacements)
    {
        if (placement.bHidden && !m_bShowHidden)
        {
            continue;
        }
        vecTransforms[placement.uModel].push_back(PlacementMatrix(
            placement.position, placement.rotation, placement.flScale, ROTATION_CONVENTIONS[m_uConvention]));
        ++m_uShownPlacements;
    }
    for (std::size_t i = 0; i < vecTransforms.size(); ++i)
    {
        m_renderer.SetInstances(m_vecRendererModels[i], vecTransforms[i]);
    }
}

void CWorldViewer::PlaceCamera(const std::string& strObject)
{
    const SLevelPlacement* pStart = nullptr;
    if (!strObject.empty())
    {
        const std::string strWanted = ToLower(strObject);
        for (const SLevelPlacement& placement : m_level.vecPlacements)
        {
            const bool bMatches =
                ToLower(m_level.vecModels[placement.uModel].strName).find(strWanted) != std::string::npos;
            if (bMatches && !placement.bHidden)
            {
                pStart = &placement;
                break;
            }
        }
        if (pStart == nullptr)
        {
            LogWarning("No visible model name contains '{}'", strObject);
        }
    }

    float flDistance = 0.0F;
    SVector3 target = {0.0F, 0.0F, 0.0F};
    if (pStart != nullptr)
    {
        target = pStart->position;
        flDistance = pStart->flScale * START_DISTANCE;
    }
    else
    {
        // Above the middle of the level.
        std::vector<float> vecX;
        std::vector<float> vecY;
        std::vector<float> vecZ;
        for (const SLevelPlacement& placement : m_level.vecPlacements)
        {
            vecX.push_back(placement.position.flX);
            vecY.push_back(placement.position.flY);
            vecZ.push_back(placement.position.flZ);
        }
        target = {Median(vecX), Median(vecY), Median(vecZ)};
        flDistance = 60.0F;
    }
    m_position = target - GetForward() * flDistance;
    m_previousPosition = m_position;
}

SVector3 CWorldViewer::GetForward() const
{
    return {-std::sin(m_flYaw) * std::cos(m_flPitch), std::cos(m_flYaw) * std::cos(m_flPitch), std::sin(m_flPitch)};
}

} // namespace amber
