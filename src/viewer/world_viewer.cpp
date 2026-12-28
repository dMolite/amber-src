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
#include "formats/text.hpp"
#include "input/input.hpp"
#include "math/placement.hpp"
#include "render/render_state.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/placement_details.hpp"
#include "world/picking.hpp"
#include "world/player_start.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace amber
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.003F; // radians per pixel
constexpr float STICK_TURN_SPEED = 2.0F;    // radians per second
// In meters. The camera flies into trigger volumes with a larger radius: to see
// all of one it would end hundreds of meters away, where its sounds are silent.
constexpr float MAX_VOLUME_TO_FACE = 10.0F;

} // namespace

std::optional<SPlacementMatch> FindPlacementRow(const std::vector<SPlacementRow>& vecRows, std::string_view strName,
                                                std::optional<std::size_t> uAfter)
{
    std::vector<std::size_t> vecSame;
    std::vector<std::size_t> vecContaining;
    for (std::size_t i = 0; i < vecRows.size(); ++i)
    {
        if (formats::EqualsIgnoringCase(vecRows[i].strName, strName))
        {
            vecSame.push_back(i);
        }
        else if (formats::ContainsIgnoringCase(vecRows[i].strName, strName))
        {
            vecContaining.push_back(i);
        }
    }
    const std::vector<std::size_t>& vecFound = vecSame.empty() ? vecContaining : vecSame;
    if (vecFound.empty())
    {
        return std::nullopt;
    }
    auto it = uAfter ? std::ranges::upper_bound(vecFound, *uAfter) : vecFound.begin();
    if (it == vecFound.end())
    {
        it = vecFound.begin();
    }
    return SPlacementMatch{
        .uPlacement = *it, .uNumber = static_cast<std::size_t>(it - vecFound.begin()) + 1, .uCount = vecFound.size()};
}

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
    if (!m_worldRenderer.Load(*m_container, strPath, m_upTextures.get()))
    {
        return false;
    }
    // Without it the overlay names the selection only by its model.
    m_structure = toolkit::ReadLevelStructure(*m_container, strError);
    if (m_structure)
    {
        m_triggers = toolkit::ReadLevelTriggers(*m_structure);
    }
    else
    {
        LogWarning("Cannot read the placements of the level: {}", strError);
    }
    BuildPlacementRows();
    const std::optional<SFlyCamera> playerStart =
        strObject.empty() && m_structure ? GetPlayerStart(*m_structure) : std::nullopt;
    m_camera = playerStart ? *playerStart : m_worldRenderer.GetWorld().GetStartCamera(strObject);
    m_previousPosition = m_camera.position;
    m_bWalking = false;
    ApplySettings();
    return true;
}

void CWorldViewer::SelectAt(float flX, float flY, float flAspect)
{
    Select(m_worldRenderer.GetWorld().Inspect(GetViewRay(m_camera, flX, flY, flAspect), m_worldRenderer.GetShown()));
    if (!m_strSelected.empty())
    {
        LogInfo("Selected {}", m_strSelected);
    }
    else
    {
        LogDebug("Nothing selected");
    }
}

void CWorldViewer::Select(const SWorldHit& hit)
{
    SelectDrawn(hit.seen ? hit.seen : hit.laid);
}

void CWorldViewer::SelectDrawn(std::optional<std::size_t> uScene)
{
    m_worldRenderer.SetSelected(uScene);
    m_selectedPlacement.reset();
    if (uScene)
    {
        const std::size_t uPlacement = m_worldRenderer.GetWorld().GetLevel().vecPlacements[*uScene].uPlacement;
        m_selectedPlacement = m_structure ? uPlacement : *uScene;
    }
    DescribeSelection();
}

void CWorldViewer::SelectPlacement(std::size_t uPlacement)
{
    if (!m_structure || uPlacement >= m_structure->vecPlacements.size())
    {
        return;
    }
    m_worldRenderer.SetSelected(m_worldRenderer.GetWorld().FindPlacement(uPlacement));
    m_selectedPlacement = uPlacement;
    DescribeSelection();
    LogInfo("Selected {}", m_strSelected);
}

bool CWorldViewer::ClearSelection()
{
    if (!m_selectedPlacement && !m_worldRenderer.GetSelected())
    {
        return false;
    }
    SelectDrawn(std::nullopt);
    LogDebug("Selection cleared");
    return true;
}

void CWorldViewer::DescribeSelection()
{
    m_strSelected.clear();
    m_selectedDetails.reset();
    if (!m_selectedPlacement)
    {
        return;
    }
    const std::optional<std::size_t> drawn = m_worldRenderer.GetSelected();
    if (!m_structure)
    {
        m_strSelected = m_worldRenderer.GetWorld().DescribePlacement(*drawn);
        return;
    }
    const toolkit::SLevelPlacement& named = m_structure->vecPlacements[*m_selectedPlacement];
    std::string strName;
    if (named.bNamed)
    {
        strName = named.strClass.empty() ? named.strName : std::format("{}  [{}]", named.strName, named.strClass);
    }
    m_selectedDetails = toolkit::DescribePlacement(*m_container, *m_structure, *m_selectedPlacement, &m_triggers);
    m_strSelected = drawn ? m_worldRenderer.GetWorld().DescribePlacement(*drawn, strName)
                          : std::format("{} (not drawn, it has no model)", strName.empty() ? "Unnamed" : strName);
}

void CWorldViewer::FlyToSelection()
{
    const std::optional<SBounds> sphere = m_worldRenderer.GetSelectedSphere();
    if (!sphere)
    {
        LogInfo("Nothing drawn to fly to");
        return;
    }
    StopWalking();
    if (GetSelectedVolume() != nullptr && sphere->flRadius > MAX_VOLUME_TO_FACE)
    {
        const CMeshHeights* pGround = m_worldRenderer.GetWorld().GetGround();
        m_flight.Start(m_camera, EnterSphere(m_camera, *sphere, pGround, SPlayerSettings().flEyeHeight));
        return;
    }
    m_flight.Start(m_camera, FaceSphere(m_camera, *sphere));
}

std::optional<SViewCircle> CWorldViewer::GetSelectionCircle(float flAspect) const
{
    const std::optional<SBounds> sphere = m_worldRenderer.GetSelectedSphere();
    if (!sphere)
    {
        return std::nullopt;
    }
    return ProjectSphere(m_camera, sphere->center, sphere->flRadius, flAspect);
}

const STriggerVolume* CWorldViewer::GetSelectedVolume() const
{
    const std::optional<std::size_t> selected = m_worldRenderer.GetSelected();
    return selected ? GetWorld().FindVolume(*selected) : nullptr;
}

std::optional<CWorldViewer::SEdge> CWorldViewer::GetSelectedEdge() const
{
    const STriggerVolume* pVolume = GetSelectedVolume();
    if (pVolume == nullptr)
    {
        return std::nullopt;
    }
    const STriggerPlayer player = GetTriggerPlayer(m_camera.position);
    return SEdge{.bInside = IsInside(*pVolume, player),
                 .flDistance = std::abs(GetPlayerDistance(*pVolume, player)),
                 .bWholeBody = pVolume->bWholeBody};
}

std::vector<SViewLine> CWorldViewer::GetTriggerLines(float flAspect) const
{
    if (!m_structure || !m_selectedPlacement)
    {
        return {};
    }
    return m_worldRenderer.GetWorld().ProjectLinks(
        m_camera, toolkit::FindTriggerLinks(m_triggers, *m_selectedPlacement), flAspect);
}

void CWorldViewer::BuildPlacementRows()
{
    m_vecPlacementRows.clear();
    m_vecPlacementNames.clear();
    if (!m_structure)
    {
        return;
    }
    // Unnamed placements are named by their model.
    const SLevel& level = m_worldRenderer.GetWorld().GetLevel();
    std::vector<const std::string*> vecModels(m_structure->vecPlacements.size(), nullptr);
    for (const SLevelPlacement& placement : level.vecPlacements)
    {
        if (placement.uPlacement < vecModels.size())
        {
            vecModels[placement.uPlacement] = &level.vecModels[placement.uModel].strName;
        }
    }
    m_vecPlacementRows.reserve(m_structure->vecPlacements.size());
    for (std::size_t i = 0; i < m_structure->vecPlacements.size(); ++i)
    {
        const toolkit::SLevelPlacement& named = m_structure->vecPlacements[i];
        SPlacementRow row;
        if (named.bNamed)
        {
            row.strName = named.strName;
        }
        else
        {
            row.strName = vecModels[i] != nullptr ? std::format("({})", *vecModels[i]) : "(unnamed)";
        }
        row.strClass = named.strClass;
        row.strSearch = formats::ToLower(row.strName + " " + row.strClass);
        m_vecPlacementNames.push_back(row.strName);
        m_vecPlacementRows.push_back(std::move(row));
    }
    std::ranges::sort(m_vecPlacementNames, formats::LessIgnoringCase);
    const auto repeated = std::ranges::unique(m_vecPlacementNames, formats::EqualsIgnoringCase);
    m_vecPlacementNames.erase(repeated.begin(), repeated.end());
}

void CWorldViewer::ApplySettings()
{
    m_camera.Apply(m_cameraSettings);
    if (m_worldRenderer.SetSettings(m_viewSettings))
    {
        // The title shows the settings again.
        m_strInspected.clear();
    }
}

void CWorldViewer::SwitchView(const CInput& input)
{
    // What is shown now, which may differ from the settings.
    const SViewSettings& shown = m_worldRenderer.GetSettings();
    if (input.WasPressed(EAction::TOGGLE_HIDDEN))
    {
        m_viewSettings.bHidden = !m_viewSettings.bHidden;
    }
    if (input.WasPressed(EAction::TOGGLE_TRIGGERS))
    {
        m_viewSettings.bTriggers = !m_viewSettings.bTriggers;
    }
    if (input.WasPressed(EAction::TOGGLE_TEXTURES))
    {
        m_viewSettings.eStyle = NextStyle(shown.eStyle);
    }
    if (input.WasPressed(EAction::TOGGLE_FOG))
    {
        m_viewSettings.ToggleAtmosphere();
    }
    if (input.WasPressed(EAction::TOGGLE_TERRAIN) && m_worldRenderer.GetWorld().HasTerrain())
    {
        m_viewSettings.eTerrainView = NextTerrainView(shown.eTerrainView);
    }
    if (input.WasPressed(EAction::TOGGLE_RELIEF))
    {
        m_viewSettings.bRelief = !m_viewSettings.bRelief;
    }
    if (input.WasPressed(EAction::TOGGLE_BOXES))
    {
        m_viewSettings.eBoxView = NextBoxView(m_viewSettings.eBoxView);
    }
    const std::size_t uCount = ROTATION_CONVENTIONS.size();
    if (input.WasPressed(EAction::NEXT_ITEM) || input.WasPressed(EAction::PREVIOUS_ITEM))
    {
        const std::size_t uStep = input.WasPressed(EAction::NEXT_ITEM) ? 1 : uCount - 1;
        m_worldRenderer.SetConvention(m_worldRenderer.GetWorld().GetConvention() + uStep);
        LogInfo("Rotation order: {}", ROTATION_CONVENTIONS[m_worldRenderer.GetWorld().GetConvention()].szName);
    }
}

void CWorldViewer::Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY)
{
    SwitchView(input);
    ApplySettings();
    if (input.WasPressed(EAction::INSPECT))
    {
        Inspect();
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
        const SMouseTurn turn = GetMouseTurn(m_cameraSettings, flMouseX, flMouseY, MOUSE_SENSITIVITY);
        flYaw += turn.flYaw;
        flPitch += turn.flPitch;
    }
    // Turning, moving or walking takes over from a flight.
    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    if (flYaw != 0.0F || flPitch != 0.0F || flMoveX != 0.0F || flMoveY != 0.0F || input.IsDown(EAction::JUMP) ||
        input.IsDown(EAction::MOVE_DOWN))
    {
        m_flight.Stop();
    }
    m_camera.Turn(flYaw, flPitch);

    if (input.WasPressed(EAction::TOGGLE_WALK))
    {
        ToggleWalking();
    }
    MoveCamera(input, flStep);
}

void CWorldViewer::PlaceCamera(const SVector3& position, float flYaw, float flPitch)
{
    m_flight.Stop();
    StopWalking();
    m_camera.position = position;
    // A jump, not a movement to be smoothed.
    m_previousPosition = position;
    m_camera.flYaw = flYaw;
    m_camera.flPitch = std::clamp(flPitch, -SFlyCamera::MAX_PITCH, SFlyCamera::MAX_PITCH);
}

void CWorldViewer::StopWalking()
{
    if (m_bWalking)
    {
        // The camera stays where the eyes were.
        m_bWalking = false;
        LogInfo("Flying");
    }
}

void CWorldViewer::ToggleWalking()
{
    m_strInspected.clear();
    m_flight.Stop();
    if (m_bWalking)
    {
        StopWalking();
        return;
    }
    const CMeshHeights* pGround = m_worldRenderer.GetWorld().GetGround();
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
    if (m_viewSettings.eTerrainView == ETerrainView::OFF)
    {
        m_viewSettings.eTerrainView = ETerrainView::SURFACE;
    }
    LogInfo("Walking from {:.1f} {:.1f} {:.1f}", m_camera.position.flX, m_camera.position.flY, m_camera.position.flZ);
}

void CWorldViewer::MoveCamera(const CInput& input, float flSeconds)
{
    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    m_previousPosition = m_camera.position;
    if (m_flight.IsFlying())
    {
        m_flight.Update(flSeconds, m_camera);
        return;
    }

    const CMeshHeights* pGround = m_worldRenderer.GetWorld().GetGround();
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

SDrawCounts CWorldViewer::Render(int iWidth, int iHeight, double dAlpha)
{
    ApplySettings();
    m_worldRenderer.SetEntered(m_viewSettings.bTriggers
                                   ? GetWorld().FindVolumesAround(GetTriggerPlayer(m_camera.position))
                                   : std::vector<std::size_t>());
    // Between the last two steps, so that the movement is smooth.
    const auto flAlpha = static_cast<float>(dAlpha);
    SFlyCamera camera = m_camera;
    camera.position = m_previousPosition + (m_camera.position - m_previousPosition) * flAlpha;
    const SDrawCounts counts = m_worldRenderer.Render(camera, iWidth, iHeight, m_flTime);
    if (iWidth > 0 && iHeight > 0)
    {
        DrawCrosshair(iWidth, iHeight);
    }
    return counts;
}

void CWorldViewer::DrawCrosshair(int iWidth, int iHeight)
{
    // Two small filled rectangles.
    constexpr int ARM = 7;
    constexpr SVector3 WHITE = {1.0F, 1.0F, 1.0F};
    FillRectangle(iWidth / 2 - ARM, iHeight / 2, 2 * ARM + 1, 1, WHITE);
    FillRectangle(iWidth / 2, iHeight / 2 - ARM, 1, 2 * ARM + 1, WHITE);
}

void CWorldViewer::Inspect()
{
    const SWorldHit hit =
        m_worldRenderer.GetWorld().Inspect({m_camera.position, m_camera.GetForward()}, m_worldRenderer.GetShown());
    Select(hit);
    if (hit.seen)
    {
        m_strInspected = m_worldRenderer.GetWorld().DescribePlacement(*hit.seen);
    }
    else if (hit.ground)
    {
        m_strInspected = m_worldRenderer.GetWorld().DescribeGround(*hit.ground);
    }
    else
    {
        m_strInspected = "nothing in the middle of the view";
    }
    LogInfo("Inspect: {}", m_strInspected);
    if (hit.hidden)
    {
        LogInfo("Inspect: behind the surface: {}", m_worldRenderer.GetWorld().DescribePlacement(*hit.hidden));
    }
}

std::string CWorldViewer::GetTitle() const
{
    const SViewSettings& shown = m_worldRenderer.GetSettings();
    std::string strTerrain;
    if (shown.eTerrainView != ETerrainView::OFF)
    {
        strTerrain = shown.eTerrainView == ETerrainView::GRID ? " - terrain grid" : " - terrain";
        if (!m_worldRenderer.GetWorld().HasSurface())
        {
            strTerrain += " (flat, no surface)";
        }
    }
    if (!m_strInspected.empty())
    {
        // In front, as long titles are cut off.
        return std::format("{} - Amber Render", m_strInspected);
    }
    const char* szBoxes = "";
    switch (shown.eBoxView)
    {
        case EBoxView::OFF:
            break;
        case EBoxView::COMPUTED:
            szBoxes = " - boxes";
            break;
        case EBoxView::HULL:
            szBoxes = " - hulls";
            break;
    }
    const std::size_t uConvention = m_worldRenderer.GetWorld().GetConvention();
    return std::format("Amber Render - {} - {} placements - rotation {} ({}/{}) - {}{}{}{}{}{}{}{}",
                       m_bWalking ? "walking" : "flying", m_worldRenderer.GetShownPlacements(),
                       ROTATION_CONVENTIONS[uConvention].szName, uConvention + 1, ROTATION_CONVENTIONS.size(),
                       GetStyleName(shown.eStyle), shown.bRelief ? "" : " - relief off",
                       shown.bHidden ? " - with hidden objects" : "", shown.bTriggers ? " - with triggers" : "",
                       shown.bFog ? "" : " - fog off", shown.bSky ? "" : " - sky off", strTerrain, szBoxes);
}

} // namespace amber
