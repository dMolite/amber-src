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
#include "viewer/picking.hpp"
#include "viewer/terrain_surface.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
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
constexpr SVector3 TERRAIN_COLOUR = {0.42F, 0.40F, 0.28F};
// Name part of the flat objects which, by our interpretation, belong onto the
// terrain, and how thick one may be to count as flat.
constexpr std::string_view TERRAIN_OBJECT_PREFIX = "trnobj";
constexpr float FLAT_THICKNESS = 0.05F;
// Heights above the surface of the lowest and highest of these objects.
constexpr float LOWEST_LIFT = 0.04F;
constexpr float HIGHEST_LIFT = 0.12F;
constexpr SMatrix4 IDENTITY = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};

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

    if (m_level.uSkyTextureId)
    {
        if (const auto image = m_textures.Decode(*m_level.uSkyTextureId))
        {
            m_uSkyTexture = m_renderer.AddTexture(*image);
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
    for (const EAction eAction : {EAction::TOGGLE_TERRAIN, EAction::TOGGLE_CORRECTION, EAction::TOGGLE_HIDDEN,
                                  EAction::TOGGLE_TEXTURES, EAction::TOGGLE_FOG, EAction::TOGGLE_RELIEF})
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
                m_eTerrainView = m_vecTerrainLooks.empty() ? ETerrainView::GRID : ETerrainView::SURFACE;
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
    if (input.WasPressed(EAction::TOGGLE_CORRECTION) && !m_vecTerrainLooks.empty())
    {
        m_bCorrected = !m_bCorrected;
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
    // Both versions of the surface, whichever is shown.
    for (std::size_t i = 0; i < m_vecTerrainLooks.size(); ++i)
    {
        const CMeshHeights heights(m_vecTerrainLooks[i].surface);
        if (const auto ground = heights.Find(placement.position.flX, placement.position.flY))
        {
            strText += std::format(", {} {:.1f}", i == 0 ? "surface" : "corrected surface", *ground);
        }
    }
    return strText;
}

void CWorldViewer::Inspect()
{
    const SRay ray = {m_position, GetForward()};
    const bool bTerrain = m_eTerrainView != ETerrainView::OFF && !m_vecTerrainLooks.empty();

    std::optional<float> ground;
    if (bTerrain)
    {
        ground = HitMesh(m_vecTerrainLooks[m_bCorrected ? 1 : 0].surface, IDENTITY, ray);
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
        const std::string& strNote =
            m_vecTerrainLooks.empty() ? m_strTerrainNote : m_vecTerrainLooks[m_bCorrected ? 1 : 0].strNote;
        strTerrain = (m_eTerrainView == ETerrainView::GRID ? " - terrain grid " : " - terrain ") + strNote;
    }
    if (!m_strInspected.empty())
    {
        // In front, as long titles are cut off.
        return std::format("{} - Amber Render", m_strInspected);
    }
    return std::format("Amber Render - {} placements - rotation {} ({}/{}) - {}{}{}{}{}", m_uShownPlacements,
                       ROTATION_CONVENTIONS[m_uConvention].szName, m_uConvention + 1, ROTATION_CONVENTIONS.size(),
                       m_eStyle == ERenderStyle::FLAT ? "flat shaded" : "textured", m_bRelief ? "" : " - relief off",
                       m_bShowHidden ? " - with hidden objects" : "", m_bAtmosphere ? "" : " - fog off", strTerrain);
}

void CWorldViewer::ApplyTerrainView()
{
    for (std::size_t i = 0; i < m_vecTerrainLooks.size(); ++i)
    {
        const bool bShown = m_eTerrainView != ETerrainView::OFF && i == (m_bCorrected ? 1U : 0U);
        for (const std::size_t uModel : m_vecTerrainLooks[i].vecModels)
        {
            m_renderer.SetInstances(uModel, bShown ? std::vector<SMatrix4>{IDENTITY} : std::vector<SMatrix4>{});
        }
        if (bShown)
        {
            // The surface stays under the grid, so that its lines are readable.
            m_renderer.SetLines(m_vecTerrainLooks[i].vecLines);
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

    m_vecDraped.assign(m_level.vecPlacements.size(), false);
    std::vector<std::vector<SDrapedInstance>> vecInstances(m_level.vecModels.size());
    for (std::size_t i = 0; i < vecObjects.size(); ++i)
    {
        const float flShare = static_cast<float>(i) / static_cast<float>(vecObjects.size());
        const std::size_t uPlacement = vecObjects[i].uPlacement;
        m_vecDraped[uPlacement] = true;
        vecInstances[m_level.vecPlacements[uPlacement].uModel].push_back(
            {vecObjects[i].transform, LOWEST_LIFT + (HIGHEST_LIFT - LOWEST_LIFT) * flShare});
    }

    const CMeshHeights ground(surface);
    for (std::size_t i = 0; i < vecInstances.size(); ++i)
    {
        if (vecInstances[i].empty())
        {
            continue;
        }
        const SLevelModel& model = m_level.vecModels[i];
        const SLevelModel draped{model.strName, DrapeMesh(model.mesh, vecInstances[i], ground), model.vecSlots,
                                 model.bHasMapping};
        look.vecModels.push_back(uploader.Add(draped));
    }
}

void CWorldViewer::UploadTerrain(CLevelUploader& uploader)
{
    if (!m_level.terrain)
    {
        return;
    }
    std::vector<SVector3> vecPlants;
    std::vector<SVector3> vecObjectMarks;
    for (const SLevelPlacement& placement : m_level.vecPlacements)
    {
        const SLevelModel& model = m_level.vecModels[placement.uModel];
        const SMatrix4 transform =
            PlacementMatrix(placement.position, placement.rotation, placement.flScale, ROTATION_CONVENTIONS.front());
        if (IsGroundPlant(model.strName))
        {
            vecPlants.push_back(FindFootPoint(model.mesh, placement.position, transform));
        }
        else if (!placement.bHidden)
        {
            AppendObjectMarks(model.strName, model.mesh, transform, vecObjectMarks);
        }
    }
    std::vector<SVector3> vecMarks = SelectGroundMarks(vecPlants);
    vecMarks.insert(vecMarks.end(), vecObjectMarks.begin(), vecObjectMarks.end());
    std::string strError;
    const auto surface = BuildTerrainSurface(*m_level.terrain, vecMarks, strError);
    if (surface)
    {
        const std::array<const SMesh*, 2> meshes = {&surface->mesh, &surface->correctedMesh};
        for (std::size_t i = 0; i < meshes.size(); ++i)
        {
            STerrainLook look;
            look.vecModels.push_back(uploader.GetRenderer().AddModel(*meshes[i], {{TERRAIN_COLOUR, NO_TEXTURE}}));
            look.vecLines = i == 0 ? surface->vecLines : surface->vecCorrectedLines;
            look.surface = *meshes[i];
            look.strNote = i == 0 ? std::format("(approximation, {} ground marks, off by {:.1f})", surface->uMarks,
                                                surface->flError)
                                  : std::format("(height correction from the marks on, off by {:.1f} at them)",
                                                surface->flCorrectedError);
            UploadDrapedObjects(uploader, *meshes[i], look);
            LogInfo("Terrain surface {}: {} triangles, {} models laid onto it", look.strNote,
                    meshes[i]->vecVertices.size() / 3, look.vecModels.size() - 1);
            m_vecTerrainLooks.push_back(std::move(look));
        }
        return;
    }
    LogWarning("No terrain surface: {}", strError);
    m_strTerrainNote = "(flat, too few ground marks for heights)";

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
        const auto uPlacement = static_cast<std::size_t>(&placement - m_level.vecPlacements.data());
        if (m_eTerrainView != ETerrainView::OFF && uPlacement < m_vecDraped.size() && m_vecDraped[uPlacement])
        {
            ++m_uShownPlacements;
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
