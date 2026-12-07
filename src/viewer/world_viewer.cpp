/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_viewer.cpp
 * Purpose: Placing the models, moving the camera and drawing the level.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/world_viewer.hpp"

#include "core/frame_timer.hpp"
#include "core/log.hpp"
#include "formats/text.hpp"
#include "input/input.hpp"
#include "math/placement.hpp"
#include "viewer/picking.hpp"
#include "viewer/terrain_surface.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <string_view>
#include <utility>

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
// Shown where the level sets no fog.
constexpr SVector3 PLAIN_BACKGROUND = {0.45F, 0.55F, 0.65F};
// How the original game turns its values into a picture is not known. These
// factors are our estimates, chosen by looking at the result.
// Distance units per unit of "FogHalf".
constexpr float FOG_DISTANCE_PER_HALF = 2000.0F;
// The sky texture repeats after this divided by the property "Scale".
constexpr float SKY_REPEAT_PER_SCALE = 300.0F;
// Distance units per second and unit of wind speed.
constexpr float SKY_DRIFT_PER_WIND = 5.0F;
// Narrows the haze above the horizon.
constexpr float SKY_HAZE_PER_FOG = 0.45F;
constexpr SVector3 TERRAIN_GRID_COLOUR = {0.2F, 1.0F, 0.35F};
// Objects which are not drawn in the game (volumes, bodies for collisions, hidden
// surfaces) are shown in this colour and opacity when asked for, whatever their
// material says. Grey stays for surfaces whose texture is missing.
constexpr SVector3 HELPER_COLOUR = {0.25F, 0.85F, 1.0F};
constexpr float HELPER_OPACITY = 0.35F;
constexpr std::size_t NO_MODEL = static_cast<std::size_t>(-1);
constexpr SVector3 TERRAIN_COLOUR = {0.42F, 0.40F, 0.28F};
// Name part of the flat objects which, by our interpretation, belong onto the
// terrain, and how thick one may be to count as flat.
constexpr std::string_view TERRAIN_OBJECT_PREFIX = "trnobj";
constexpr float FLAT_THICKNESS = 0.05F;
// Height of these objects above the surface. What covers what is decided by the
// order of drawing, not by this.
constexpr float TERRAIN_OBJECT_LIFT = 0.01F;
constexpr SMatrix4 IDENTITY = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};

using formats::ToLower;

// The middle value, which single placements far away do not move.
float Median(std::vector<float> vecValues)
{
    const auto middle = vecValues.begin() + static_cast<std::ptrdiff_t>(vecValues.size() / 2);
    std::nth_element(vecValues.begin(), middle, vecValues.end());
    return *middle;
}

// The edges of all cells of the terrain as pairs of points, flat at one height.
std::vector<SVector3> BuildTerrainGrid(const formats::STerrain& terrain, float flHeight)
{
    const float flStep = terrain.flWidth / static_cast<float>(terrain.uGridSize);
    const auto Point = [&](std::uint32_t uX, std::uint32_t uY)
    {
        return SVector3{terrain.flMinX + static_cast<float>(uX) * flStep,
                        terrain.flMinY + static_cast<float>(uY) * flStep, flHeight};
    };

    std::vector<SVector3> vecPoints;
    vecPoints.reserve(terrain.vecLeaves.size() * 4 + 4);
    // The lower and left edges of all cells, and the upper and right edge of the
    // area, together give every edge.
    for (const formats::STerrainSquare& cell : terrain.vecLeaves)
    {
        const SVector3 corner = Point(cell.uX, cell.uY);
        vecPoints.insert(vecPoints.end(),
                         {corner, Point(cell.uX + cell.uSize, cell.uY), corner, Point(cell.uX, cell.uY + cell.uSize)});
    }
    const std::uint32_t uEnd = terrain.uGridSize;
    vecPoints.insert(vecPoints.end(), {Point(0, uEnd), Point(uEnd, uEnd), Point(uEnd, 0), Point(uEnd, uEnd)});
    return vecPoints;
}

} // namespace

bool CWorldViewer::Load(const std::string& strPath, const std::string& strObject)
{
    auto level = LoadLevel(strPath, m_upTextures);
    if (!level || !m_renderer.Create())
    {
        return false;
    }
    // Without textures the models are shown flat shaded.
    if (!m_upTextures || !m_upTextures->finder)
    {
        m_eStyle = ERenderStyle::FLAT;
    }
    m_level = std::move(*level);
    if (m_level.vecPlacements.empty())
    {
        LogError("'{}' has no placements", strPath);
        return false;
    }

    CLevelUploader uploader(m_renderer, m_upTextures.get());
    m_vecRendererModels.clear();
    for (const SLevelModel& model : m_level.vecModels)
    {
        m_vecRendererModels.push_back(uploader.Add(model));
    }
    LogInfo("World viewer: {} textures, {} material slots without their texture", uploader.GetTextureCount(),
            uploader.GetMissingCount());
    UploadHelperModels();

    if (m_level.uSkyTextureId && m_upTextures)
    {
        std::string strError;
        if (const auto image = toolkit::DecodeLevelTexture(*m_upTextures, *m_level.uSkyTextureId, strError))
        {
            m_uSkyTexture = m_renderer.AddTexture(*image);
        }
        else
        {
            LogWarning("Cannot decode the sky texture: {}", strError);
        }
    }

    UploadTerrain(uploader);
    UpdateInstances();
    PlaceCamera(strObject);
    return true;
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

    if (input.WasPressed(EAction::TOGGLE_FOG))
    {
        m_bAtmosphere = !m_bAtmosphere;
        bTitleChanged = true;
    }
    if (input.WasPressed(EAction::TOGGLE_TERRAIN) && m_level.terrain)
    {
        switch (m_eTerrainView)
        {
            case ETerrainView::OFF:
                m_eTerrainView = m_terrainLook ? ETerrainView::SURFACE : ETerrainView::GRID;
                break;
            case ETerrainView::SURFACE:
                m_eTerrainView = ETerrainView::GRID;
                break;
            case ETerrainView::GRID:
                m_eTerrainView = ETerrainView::OFF;
                break;
        }
        ApplyTerrainView();
        bTitleChanged = true;
    }

    if (input.WasPressed(EAction::INSPECT))
    {
        Inspect();
        bTitleChanged = true;
    }

    if (input.WasPressed(EAction::TOGGLE_RELIEF))
    {
        m_bRelief = !m_bRelief;
        bTitleChanged = true;
    }

    const auto flStep = static_cast<float>(CFrameTimer::TICK_SECONDS);
    m_flTime += flStep;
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

    if (input.WasPressed(EAction::TOGGLE_WALK))
    {
        ToggleWalking();
        bTitleChanged = true;
    }
    MoveCamera(input, flStep);
    return bTitleChanged;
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
    if (!m_ground)
    {
        LogWarning("Cannot walk: the level has no terrain surface");
        return;
    }
    if (!m_player.Spawn(*m_ground, m_position.flX, m_position.flY))
    {
        LogWarning("Cannot walk: no terrain below the camera");
        return;
    }
    m_bWalking = true;
    // A jump of the camera, not a movement to be smoothed.
    m_position = m_player.GetEyePosition();
    if (m_eTerrainView == ETerrainView::OFF)
    {
        m_eTerrainView = ETerrainView::SURFACE;
        ApplyTerrainView();
    }
    LogInfo("Walking from {:.1f} {:.1f} {:.1f}", m_position.flX, m_position.flY, m_position.flZ);
}

void CWorldViewer::MoveCamera(const CInput& input, float flSeconds)
{
    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    m_previousPosition = m_position;

    if (m_bWalking)
    {
        SPlayerCommand command;
        command.flForward = flMoveY;
        command.flRight = flMoveX;
        command.flYaw = m_flYaw;
        command.bRun = input.IsDown(EAction::FAST);
        command.bJump = input.WasPressed(EAction::JUMP);
        m_player.Step(command, *m_ground, flSeconds);
        m_position = m_player.GetEyePosition();
        return;
    }

    const float flUp = (input.IsDown(EAction::JUMP) ? 1.0F : 0.0F) - (input.IsDown(EAction::MOVE_DOWN) ? 1.0F : 0.0F);
    const float flDistance = MOVE_SPEED * flSeconds * (input.IsDown(EAction::FAST) ? FAST_FACTOR : 1.0F);
    const SVector3 right = {std::cos(m_flYaw), std::sin(m_flYaw), 0.0F};
    m_position = m_position + GetForward() * (flMoveY * flDistance) + right * (flMoveX * flDistance) +
                 SVector3{0.0F, 0.0F, flUp * flDistance};
}

void CWorldViewer::Render(int iWidth, int iHeight, double dAlpha) const
{
    gl::Viewport(0, 0, iWidth, iHeight);
    gl::ClearColor(PLAIN_BACKGROUND.flX, PLAIN_BACKGROUND.flY, PLAIN_BACKGROUND.flZ, 1.0F);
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

    const SFog fog = DrawBackground(eye, flAspect);
    // A fixed sun.
    const SVector3 light = Normalize({0.4F, 0.3F, 0.85F});
    const SMatrix4 viewProjection = Multiply(projection, view);
    m_renderer.Draw(viewProjection, light, m_eStyle, false, fog, m_bRelief);
    if (m_eTerrainView == ETerrainView::GRID)
    {
        m_renderer.DrawLines(viewProjection, TERRAIN_GRID_COLOUR);
    }
    DrawCrosshair(iWidth, iHeight);
}

void CWorldViewer::DrawCrosshair(int iWidth, int iHeight) const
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

std::string CWorldViewer::DescribePlacement(std::size_t uPlacement) const
{
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    const SLevelModel& model = m_level.vecModels[placement.uModel];
    const SMatrix4 transform =
        PlacementMatrix(placement.position, placement.rotation, placement.flScale, ROTATION_CONVENTIONS[m_uConvention]);
    float flLowest = placement.position.flZ;
    float flHighest = placement.position.flZ;
    for (const SMeshVertex& vertex : model.mesh.vecVertices)
    {
        const float flZ = TransformPoint(transform, vertex.position).flZ;
        flLowest = std::min(flLowest, flZ);
        flHighest = std::max(flHighest, flZ);
    }
    std::string strText = std::format("{} (placement {}) at {:.1f} {:.1f} {:.1f}, reaches from {:.1f} to {:.1f}",
                                      model.strName, uPlacement, placement.position.flX, placement.position.flY,
                                      placement.position.flZ, flLowest, flHighest);
    if (m_ground)
    {
        if (const auto ground = m_ground->Find(placement.position.flX, placement.position.flY))
        {
            strText += std::format(", surface {:.1f}", *ground);
        }
    }
    return strText;
}

void CWorldViewer::Inspect()
{
    const SRay ray = {m_position, GetForward()};
    const bool bTerrain = m_eTerrainView != ETerrainView::OFF && m_terrainLook.has_value();

    std::optional<float> ground;
    if (bTerrain)
    {
        ground = HitMesh(m_terrainLook->surface, IDENTITY, ray);
    }

    // The nearest object in front of the surface, and the nearest one behind it,
    // which the surface hides.
    std::optional<std::pair<float, std::size_t>> seen;
    std::optional<std::pair<float, std::size_t>> hidden;
    std::vector<SBounds> vecBounds;
    vecBounds.reserve(m_level.vecModels.size());
    for (const SLevelModel& model : m_level.vecModels)
    {
        vecBounds.push_back(ComputeBounds(model.mesh.vecVertices));
    }
    for (std::size_t i = 0; i < m_level.vecPlacements.size(); ++i)
    {
        const SLevelPlacement& placement = m_level.vecPlacements[i];
        // Objects laid onto the surface are found by the point on the surface.
        if ((placement.bHidden && !m_bShowHidden) || (bTerrain && i < m_vecDraped.size() && m_vecDraped[i]))
        {
            continue;
        }
        const SMatrix4 transform = PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                   ROTATION_CONVENTIONS[m_uConvention]);
        const SBounds& bounds = vecBounds[placement.uModel];
        if (!PassesSphere(ray, TransformPoint(transform, bounds.center), bounds.flRadius * placement.flScale))
        {
            continue;
        }
        if (const auto distance = HitMesh(m_level.vecModels[placement.uModel].mesh, transform, ray))
        {
            auto& best = !ground || *distance <= *ground ? seen : hidden;
            if (!best || *distance < best->first)
            {
                best = std::make_pair(*distance, i);
            }
        }
    }

    m_strInspected.clear();
    if (seen)
    {
        const std::string strText = DescribePlacement(seen->second);
        LogInfo("Inspect: {}", strText);
        m_strInspected = strText;
    }
    else if (ground)
    {
        const SVector3 point = ray.origin + ray.direction * *ground;
        // The flat objects which lie on this point of the surface.
        std::string strLaid;
        const SRay down = {{point.flX, point.flY, 100000.0F}, {0.0F, 0.0F, -1.0F}};
        for (std::size_t i = 0; i < m_vecDraped.size(); ++i)
        {
            const SLevelPlacement& placement = m_level.vecPlacements[i];
            if (!m_vecDraped[i])
            {
                continue;
            }
            const SMatrix4 transform = PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                       ROTATION_CONVENTIONS.front());
            if (HitMesh(m_level.vecModels[placement.uModel].mesh, transform, down))
            {
                strLaid += (strLaid.empty() ? "" : ", ") + m_level.vecModels[placement.uModel].strName;
            }
        }
        m_strInspected = std::format("surface at {:.1f} {:.1f} {:.1f}{}{}", point.flX, point.flY, point.flZ,
                                     strLaid.empty() ? "" : ", lying there: ", strLaid);
        LogInfo("Inspect: {}", m_strInspected);
    }
    else
    {
        m_strInspected = "nothing in the middle of the view";
        LogInfo("Inspect: {}", m_strInspected);
    }
    if (hidden)
    {
        LogInfo("Inspect: behind the surface: {}", DescribePlacement(hidden->second));
    }
}

SFog CWorldViewer::DrawBackground(const SVector3& eye, float flAspect) const
{
    SFog fog;
    // The flat shaded view shows the shapes only.
    if (!m_bAtmosphere || m_eStyle == ERenderStyle::FLAT)
    {
        return fog;
    }
    if (m_level.fog)
    {
        fog = {m_level.fog->colour, m_level.fog->flHalf * FOG_DISTANCE_PER_HALF, eye};
    }
    if (!m_level.fog && !m_level.sky)
    {
        return fog;
    }

    const SVector3 forward = GetForward();
    const SVector3 right = Normalize(Cross(forward, {0.0F, 0.0F, 1.0F}));
    const float flHalfHeight = std::tan(VERTICAL_FOV * 0.5F);

    SSkyView sky{};
    sky.forward = forward;
    sky.right = right * (flHalfHeight * flAspect);
    sky.up = Cross(right, forward) * flHalfHeight;
    sky.horizonColour = m_level.fog ? m_level.fog->colour : PLAIN_BACKGROUND;
    if (m_level.sky && m_level.sky->flScale > 0.0F)
    {
        const SLevelSky& values = *m_level.sky;
        sky.uTexture = m_uSkyTexture;
        sky.flHeight = values.flHeight;
        sky.flRepeat = SKY_REPEAT_PER_SCALE / values.flScale;
        const float flDrift = m_flTime * SKY_DRIFT_PER_WIND;
        sky.offset = {eye.flX + values.wind.flX * flDrift, eye.flY + values.wind.flY * flDrift};
        // Read as shares of the way from straight up down to the horizon.
        sky.flHazeFull = (1.0F - values.flFogFar) * SKY_HAZE_PER_FOG;
        sky.flHazeEnd = (1.0F - values.flFogNear) * SKY_HAZE_PER_FOG;
    }
    m_renderer.DrawSky(sky);
    return fog;
}

std::string CWorldViewer::GetTitle() const
{
    std::string strTerrain;
    if (m_eTerrainView != ETerrainView::OFF)
    {
        strTerrain = m_eTerrainView == ETerrainView::GRID ? " - terrain grid" : " - terrain";
        if (!m_terrainLook)
        {
            strTerrain += " (flat, no surface)";
        }
    }
    if (!m_strInspected.empty())
    {
        // In front, as long titles are cut off.
        return std::format("{} - Amber Render", m_strInspected);
    }
    return std::format("Amber Render - {} - {} placements - rotation {} ({}/{}) - {}{}{}{}{}",
                       m_bWalking ? "walking" : "flying", m_uShownPlacements,
                       ROTATION_CONVENTIONS[m_uConvention].szName, m_uConvention + 1, ROTATION_CONVENTIONS.size(),
                       m_eStyle == ERenderStyle::FLAT ? "flat shaded" : "textured", m_bRelief ? "" : " - relief off",
                       m_bShowHidden ? " - with hidden objects" : "", m_bAtmosphere ? "" : " - fog off", strTerrain);
}

void CWorldViewer::ApplyTerrainView()
{
    if (m_terrainLook)
    {
        const bool bShown = m_eTerrainView != ETerrainView::OFF;
        for (const std::size_t uModel : m_terrainLook->vecModels)
        {
            m_renderer.SetInstances(uModel, bShown ? std::vector<SMatrix4>{IDENTITY} : std::vector<SMatrix4>{});
        }
        if (bShown)
        {
            // The surface stays under the grid, so that its lines are readable.
            m_renderer.SetLines(m_terrainLook->vecLines);
        }
    }
    // The laid objects replace their flat copies.
    UpdateInstances();
}

void CWorldViewer::UploadDrapedObjects(CLevelUploader& uploader, const SMesh& surface, STerrainLook& look)
{
    struct SFlatObject
    {
        std::size_t uPlacement;
        SMatrix4 transform;
        float flArea;
    };
    std::vector<SFlatObject> vecObjects;
    for (std::size_t i = 0; i < m_level.vecPlacements.size(); ++i)
    {
        const SLevelPlacement& placement = m_level.vecPlacements[i];
        const SLevelModel& model = m_level.vecModels[placement.uModel];
        if (placement.bHidden || !ToLower(model.strName).starts_with(TERRAIN_OBJECT_PREFIX))
        {
            continue;
        }
        const SMatrix4 transform =
            PlacementMatrix(placement.position, placement.rotation, placement.flScale, ROTATION_CONVENTIONS.front());
        SVector3 low = TransformPoint(transform, model.mesh.vecVertices.front().position);
        SVector3 high = low;
        for (const SMeshVertex& vertex : model.mesh.vecVertices)
        {
            const SVector3 point = TransformPoint(transform, vertex.position);
            low = {std::min(low.flX, point.flX), std::min(low.flY, point.flY), std::min(low.flZ, point.flZ)};
            high = {std::max(high.flX, point.flX), std::max(high.flY, point.flY), std::max(high.flZ, point.flZ)};
        }
        if (high.flZ - low.flZ < FLAT_THICKNESS)
        {
            vecObjects.push_back({i, transform, (high.flX - low.flX) * (high.flY - low.flY)});
        }
    }
    // How the game orders overlapping ones is not known; here small ones lie on
    // top of large ones.
    std::stable_sort(vecObjects.begin(), vecObjects.end(),
                     [](const SFlatObject& a, const SFlatObject& b) { return a.flArea > b.flArea; });

    // All copies go into one overlay in this order, which puts later ones on top.
    // Its material slots are those of all the models used, one after another.
    SLevelModel overlay;
    overlay.strName = "terrain objects";
    overlay.bHasMapping = true;
    std::vector<std::optional<std::uint32_t>> vecFirstSlots(m_level.vecModels.size());
    m_vecDraped.assign(m_level.vecPlacements.size(), false);
    const CMeshHeights ground(surface);
    for (const SFlatObject& object : vecObjects)
    {
        m_vecDraped[object.uPlacement] = true;
        const std::size_t uModel = m_level.vecPlacements[object.uPlacement].uModel;
        const SLevelModel& model = m_level.vecModels[uModel];
        if (!vecFirstSlots[uModel])
        {
            vecFirstSlots[uModel] = static_cast<std::uint32_t>(overlay.vecSlots.size());
            overlay.vecSlots.insert(overlay.vecSlots.end(), model.vecSlots.begin(), model.vecSlots.end());
        }
        const std::vector<SDrapedInstance> vecInstance = {{object.transform, TERRAIN_OBJECT_LIFT}};
        const SMesh draped = DrapeMesh(model.mesh, vecInstance, ground);
        for (const SMeshPart& part : draped.vecParts)
        {
            // A slot which the model lacks stays one which does not exist.
            const std::uint32_t uSlot = part.uMaterialSlot < model.vecSlots.size()
                                            ? *vecFirstSlots[uModel] + part.uMaterialSlot
                                            : std::numeric_limits<std::uint32_t>::max();
            std::vector<SMeshPart>& vecParts = overlay.mesh.vecParts;
            if (!vecParts.empty() && vecParts.back().uMaterialSlot == uSlot)
            {
                vecParts.back().uVertexCount += part.uVertexCount;
            }
            else
            {
                vecParts.push_back({uSlot, overlay.mesh.vecVertices.size() + part.uFirstVertex, part.uVertexCount});
            }
        }
        overlay.mesh.vecVertices.insert(overlay.mesh.vecVertices.end(), draped.vecVertices.begin(),
                                        draped.vecVertices.end());
    }
    if (!overlay.mesh.vecVertices.empty())
    {
        look.vecModels.push_back(uploader.Add(overlay, true));
    }
}
void CWorldViewer::UploadTerrain(CLevelUploader& uploader)
{
    m_ground.reset();
    m_bWalking = false;
    if (!m_level.terrain)
    {
        return;
    }
    std::string strError;
    if (const auto surface = BuildTerrainSurface(*m_level.terrain, strError))
    {
        STerrainLook look;
        look.vecModels.push_back(uploader.GetRenderer().AddModel(surface->mesh, {{TERRAIN_COLOUR, NO_TEXTURE}}));
        look.vecLines = surface->vecLines;
        look.surface = surface->mesh;
        UploadDrapedObjects(uploader, surface->mesh, look);
        LogInfo("Terrain surface: {} triangles, {} flat objects laid onto it", surface->mesh.vecVertices.size() / 3,
                std::count(m_vecDraped.begin(), m_vecDraped.end(), true));
        m_terrainLook = std::move(look);
        m_ground.emplace(m_terrainLook->surface);
        return;
    }
    LogWarning("No terrain surface: {}", strError);
    // Without a surface the middle height of the placements puts the grid close
    // to where most of them stand.
    std::vector<float> vecZ;
    vecZ.reserve(m_level.vecPlacements.size());
    for (const SLevelPlacement& placement : m_level.vecPlacements)
    {
        vecZ.push_back(placement.position.flZ);
    }
    m_renderer.SetLines(BuildTerrainGrid(*m_level.terrain, vecZ.empty() ? 0.0F : Median(vecZ)));
}

void CWorldViewer::UploadHelperModels()
{
    std::vector<bool> vecHasHidden(m_level.vecModels.size(), false);
    for (const SLevelPlacement& placement : m_level.vecPlacements)
    {
        if (placement.bHidden)
        {
            vecHasHidden[placement.uModel] = true;
        }
    }
    m_vecHelperModels.assign(m_level.vecModels.size(), NO_MODEL);
    for (std::size_t i = 0; i < m_level.vecModels.size(); ++i)
    {
        if (!vecHasHidden[i])
        {
            continue;
        }
        const SMesh& mesh = m_level.vecModels[i].mesh;
        const std::vector<SSurface> vecSurfaces(mesh.vecParts.size(), {HELPER_COLOUR, NO_TEXTURE, HELPER_OPACITY});
        m_vecHelperModels[i] = m_renderer.AddModel(mesh, vecSurfaces);
    }
}

void CWorldViewer::UpdateInstances()
{
    std::vector<std::vector<SMatrix4>> vecTransforms(m_level.vecModels.size());
    std::vector<std::vector<SMatrix4>> vecHelperTransforms(m_level.vecModels.size());
    m_uShownPlacements = 0;
    for (const SLevelPlacement& placement : m_level.vecPlacements)
    {
        if (placement.bHidden && !m_bShowHidden)
        {
            continue;
        }
        const auto uPlacement = static_cast<std::size_t>(&placement - m_level.vecPlacements.data());
        if (m_eTerrainView != ETerrainView::OFF && uPlacement < m_vecDraped.size() && m_vecDraped[uPlacement])
        {
            ++m_uShownPlacements;
            continue;
        }
        const SMatrix4 transform = PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                   ROTATION_CONVENTIONS[m_uConvention]);
        (placement.bHidden ? vecHelperTransforms : vecTransforms)[placement.uModel].push_back(transform);
        ++m_uShownPlacements;
    }
    for (std::size_t i = 0; i < vecTransforms.size(); ++i)
    {
        m_renderer.SetInstances(m_vecRendererModels[i], vecTransforms[i]);
        if (m_vecHelperModels[i] != NO_MODEL)
        {
            m_renderer.SetInstances(m_vecHelperModels[i], vecHelperTransforms[i]);
        }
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
