/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_viewer.cpp
 * Purpose: Moving the camera through a level by keyboard, mouse and gamepad,
 *          and switching what the scene shows.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/world_viewer.hpp"

#include "core/frame_timer.hpp"
#include "core/log.hpp"
#include "input/input.hpp"
#include "math/placement.hpp"
#include "render/gl/gl_loader.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/placement_details.hpp"
#include "viewer/picking.hpp"

#include <format>

namespace amber
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.003F; // radians per pixel
constexpr float STICK_TURN_SPEED = 2.0F;    // radians per second

} // namespace

bool CWorldViewer::Load(const std::string& strPath, const std::string& strObject)
{
    std::string strError;
    m_container = toolkit::OpenLevel(toolkit::PathFromUtf8(strPath), strError);
    if (!m_container)
    {
        LogError("Cannot load '{}': {}", strPath, strError);
        return false;
    }
    m_upTextures = LoadLevelTextures(*m_container, strPath);
    if (!m_scene.Load(*m_container, strPath, m_upTextures.get()))
    {
        return false;
    }
    // Without it the overlay names the selection only by its model.
    m_structure = toolkit::ReadLevelStructure(*m_container, strError);
    if (!m_structure)
    {
        LogWarning("Cannot read the placements of the level: {}", strError);
    }
    m_camera = m_scene.GetStartCamera(strObject);
    m_previousPosition = m_camera.position;
    m_bWalking = false;
    return true;
}

void CWorldViewer::SelectAt(float flX, float flY, float flAspect)
{
    Select(m_scene.Inspect(CLevelScene::GetViewRay(m_camera, flX, flY, flAspect)));
    if (!m_strSelected.empty())
    {
        LogInfo("Selected {}", m_strSelected);
    }
    else
    {
        LogDebug("Nothing selected");
    }
}

void CWorldViewer::Select(const SSceneHit& hit)
{
    const std::optional<std::size_t> selected = hit.seen ? hit.seen : hit.laid;
    m_scene.SetSelected(selected);
    m_strSelected.clear();
    m_selectedDetails.reset();
    if (!selected)
    {
        return;
    }
    const std::size_t uPlacement = m_scene.GetLevel().vecPlacements[*selected].uPlacement;
    std::string strName;
    if (m_structure && uPlacement < m_structure->vecPlacements.size())
    {
        const toolkit::SLevelPlacement& named = m_structure->vecPlacements[uPlacement];
        if (named.bNamed)
        {
            strName = named.strClass.empty() ? named.strName : std::format("{}  [{}]", named.strName, named.strClass);
        }
        m_selectedDetails = toolkit::DescribePlacement(*m_container, *m_structure, uPlacement);
    }
    m_strSelected = m_scene.DescribePlacement(*selected, strName);
}

bool CWorldViewer::Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY)
{
    bool bTitleChanged = false;
    for (const EAction eAction : {EAction::TOGGLE_TERRAIN, EAction::TOGGLE_HIDDEN, EAction::TOGGLE_TEXTURES,
                                  EAction::TOGGLE_FOG, EAction::TOGGLE_RELIEF, EAction::TOGGLE_WALK})
    {
        if (input.WasPressed(eAction))
        {
            m_strInspected.clear();
        }
    }
    const std::size_t uCount = ROTATION_CONVENTIONS.size();
    if (input.WasPressed(EAction::NEXT_ITEM) || input.WasPressed(EAction::PREVIOUS_ITEM))
    {
        const std::size_t uStep = input.WasPressed(EAction::NEXT_ITEM) ? 1 : uCount - 1;
        m_scene.SetConvention(m_scene.GetConvention() + uStep);
        bTitleChanged = true;
        LogInfo("Rotation order: {}", ROTATION_CONVENTIONS[m_scene.GetConvention()].szName);
    }
    if (input.WasPressed(EAction::TOGGLE_HIDDEN))
    {
        m_scene.SetShowHidden(!m_scene.IsShowingHidden());
        bTitleChanged = true;
    }
    if (input.WasPressed(EAction::TOGGLE_TEXTURES))
    {
        m_scene.SetStyle(m_scene.GetStyle() == ERenderStyle::FLAT ? ERenderStyle::TEXTURED : ERenderStyle::FLAT);
        bTitleChanged = true;
    }
    if (input.WasPressed(EAction::TOGGLE_FOG))
    {
        m_scene.SetAtmosphere(!m_scene.HasAtmosphere());
        bTitleChanged = true;
    }
    if (input.WasPressed(EAction::TOGGLE_TERRAIN) && m_scene.HasTerrain())
    {
        NextTerrainView();
        bTitleChanged = true;
    }
    if (input.WasPressed(EAction::INSPECT))
    {
        Inspect();
        bTitleChanged = true;
    }
    if (input.WasPressed(EAction::TOGGLE_RELIEF))
    {
        m_scene.SetRelief(!m_scene.HasRelief());
        bTitleChanged = true;
    }

    const auto flStep = static_cast<float>(CFrameTimer::TICK_SECONDS);
    m_flTime += flStep;
    float flLookX = 0.0F;
    float flLookY = 0.0F;
    input.GetLookAxis(flLookX, flLookY);
    float flYaw = -flLookX * STICK_TURN_SPEED * flStep;
    float flPitch = flLookY * STICK_TURN_SPEED * flStep;
    if (bMouseCaptured)
    {
        flYaw -= flMouseX * MOUSE_SENSITIVITY;
        flPitch -= flMouseY * MOUSE_SENSITIVITY;
    }
    m_camera.Turn(flYaw, flPitch);

    if (input.WasPressed(EAction::TOGGLE_WALK))
    {
        ToggleWalking();
        bTitleChanged = true;
    }
    MoveCamera(input, flStep);
    return bTitleChanged;
}

void CWorldViewer::NextTerrainView()
{
    switch (m_scene.GetTerrainView())
    {
        case ETerrainView::OFF:
            m_scene.SetTerrainView(m_scene.HasSurface() ? ETerrainView::SURFACE : ETerrainView::GRID);
            break;
        case ETerrainView::SURFACE:
            m_scene.SetTerrainView(ETerrainView::GRID);
            break;
        case ETerrainView::GRID:
            m_scene.SetTerrainView(ETerrainView::OFF);
            break;
    }
}

void CWorldViewer::ToggleWalking()
{
    if (m_bWalking)
    {
        // The camera stays where the eyes were.
        m_bWalking = false;
        LogInfo("Flying");
        return;
    }
    const CMeshHeights* pGround = m_scene.GetGround();
    if (pGround == nullptr)
    {
        LogWarning("Cannot walk: the level has no terrain surface");
        return;
    }
    if (!m_player.Spawn(*pGround, m_camera.position.flX, m_camera.position.flY))
    {
        LogWarning("Cannot walk: no terrain below the camera");
        return;
    }
    m_bWalking = true;
    // A jump of the camera, not a movement to be smoothed.
    m_camera.position = m_player.GetEyePosition();
    if (m_scene.GetTerrainView() == ETerrainView::OFF)
    {
        m_scene.SetTerrainView(ETerrainView::SURFACE);
    }
    LogInfo("Walking from {:.1f} {:.1f} {:.1f}", m_camera.position.flX, m_camera.position.flY, m_camera.position.flZ);
}

void CWorldViewer::MoveCamera(const CInput& input, float flSeconds)
{
    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    m_previousPosition = m_camera.position;

    const CMeshHeights* pGround = m_scene.GetGround();
    if (m_bWalking && pGround != nullptr)
    {
        SPlayerCommand command;
        command.flForward = flMoveY;
        command.flRight = flMoveX;
        command.flYaw = m_camera.flYaw;
        command.bRun = input.IsDown(EAction::FAST);
        command.bJump = input.WasPressed(EAction::JUMP);
        m_player.Step(command, *pGround, flSeconds);
        m_camera.position = m_player.GetEyePosition();
        return;
    }

    const float flUp = (input.IsDown(EAction::JUMP) ? 1.0F : 0.0F) - (input.IsDown(EAction::MOVE_DOWN) ? 1.0F : 0.0F);
    m_camera.Fly(flMoveY, flMoveX, flUp, flSeconds, input.IsDown(EAction::FAST));
}

void CWorldViewer::Render(int iWidth, int iHeight, double dAlpha) const
{
    // Between the last two steps, so that the movement is smooth.
    const auto flAlpha = static_cast<float>(dAlpha);
    SFlyCamera camera = m_camera;
    camera.position = m_previousPosition + (m_camera.position - m_previousPosition) * flAlpha;
    m_scene.Render(camera, iWidth, iHeight, m_flTime);
    if (iWidth > 0 && iHeight > 0)
    {
        DrawCrosshair(iWidth, iHeight);
    }
}

void CWorldViewer::DrawCrosshair(int iWidth, int iHeight)
{
    // Two small filled rectangles, which needs no shader of its own.
    constexpr int ARM = 7;
    gl::Enable(GL_SCISSOR_TEST);
    gl::ClearColor(1.0F, 1.0F, 1.0F, 1.0F);
    gl::Scissor(iWidth / 2 - ARM, iHeight / 2, 2 * ARM + 1, 1);
    gl::Clear(GL_COLOR_BUFFER_BIT);
    gl::Scissor(iWidth / 2, iHeight / 2 - ARM, 1, 2 * ARM + 1);
    gl::Clear(GL_COLOR_BUFFER_BIT);
    gl::Disable(GL_SCISSOR_TEST);
}

void CWorldViewer::Inspect()
{
    const SSceneHit hit = m_scene.Inspect({m_camera.position, m_camera.GetForward()});
    Select(hit);
    if (hit.seen)
    {
        m_strInspected = m_scene.DescribePlacement(*hit.seen);
    }
    else if (hit.ground)
    {
        m_strInspected = m_scene.DescribeGround(*hit.ground);
    }
    else
    {
        m_strInspected = "nothing in the middle of the view";
    }
    LogInfo("Inspect: {}", m_strInspected);
    if (hit.hidden)
    {
        LogInfo("Inspect: behind the surface: {}", m_scene.DescribePlacement(*hit.hidden));
    }
}

std::string CWorldViewer::GetTitle() const
{
    std::string strTerrain;
    if (m_scene.GetTerrainView() != ETerrainView::OFF)
    {
        strTerrain = m_scene.GetTerrainView() == ETerrainView::GRID ? " - terrain grid" : " - terrain";
        if (!m_scene.HasSurface())
        {
            strTerrain += " (flat, no surface)";
        }
    }
    if (!m_strInspected.empty())
    {
        // In front, as long titles are cut off.
        return std::format("{} - Amber Render", m_strInspected);
    }
    const std::size_t uConvention = m_scene.GetConvention();
    return std::format(
        "Amber Render - {} - {} placements - rotation {} ({}/{}) - {}{}{}{}{}", m_bWalking ? "walking" : "flying",
        m_scene.GetShownPlacements(), ROTATION_CONVENTIONS[uConvention].szName, uConvention + 1,
        ROTATION_CONVENTIONS.size(), m_scene.GetStyle() == ERenderStyle::FLAT ? "flat shaded" : "textured",
        m_scene.HasRelief() ? "" : " - relief off", m_scene.IsShowingHidden() ? " - with hidden objects" : "",
        m_scene.HasAtmosphere() ? "" : " - fog off", strTerrain);
}

} // namespace amber
