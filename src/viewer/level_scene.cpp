/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_scene.cpp
 * Purpose: Placing the models of a level, its terrain, fog and sky, and finding
 *          what the camera looks at.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/level_scene.hpp"

#include "core/log.hpp"
#include "formats/text.hpp"
#include "math/placement.hpp"
#include "render/gl/gl_loader.hpp"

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

constexpr float NEAR_PLANE = 0.3F;
constexpr float FAR_PLANE = 12000.0F;
// Distance of the camera from an object it starts at, in sizes of that object.
constexpr float START_DISTANCE = 4.0F;
// Distance of the camera from the middle of a level it starts above.
constexpr float OVERVIEW_DISTANCE = 60.0F;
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
constexpr SVector3 TERRAIN_GRID_COLOR = {0.2F, 1.0F, 0.35F};
// Objects which are not drawn in the game (volumes, bodies for collisions, hidden
// surfaces) are shown in this color and opacity when asked for, whatever their
// material says. Grey stays for surfaces whose texture is missing.
constexpr SVector3 HELPER_COLOR = {0.25F, 0.85F, 1.0F};
constexpr float HELPER_OPACITY = 0.35F;
constexpr std::size_t NO_MODEL = static_cast<std::size_t>(-1);
constexpr SVector3 TERRAIN_COLOR = {0.42F, 0.40F, 0.28F};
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

bool CLevelScene::Load(const std::string& strPath)
{
    auto level = LoadLevel(strPath, m_upTextures);
    m_pTextures = m_upTextures.get();
    return Upload(std::move(level), strPath);
}

bool CLevelScene::Load(const formats::CContainer& container, const std::string& strPath,
                       const toolkit::SLevelTextures* pTextures)
{
    m_upTextures.reset();
    m_pTextures = pTextures;
    return Upload(LoadLevel(container, strPath, pTextures), strPath);
}

bool CLevelScene::Upload(std::optional<SLevel> level, const std::string& strPath)
{
    if (!level || !m_renderer.Create())
    {
        return false;
    }
    // Without textures the models are shown flat shaded.
    if (m_pTextures == nullptr || !m_pTextures->finder)
    {
        m_eStyle = ERenderStyle::FLAT;
    }
    m_level = std::move(*level);
    if (m_level.vecPlacements.empty())
    {
        LogError("'{}' has no placements", strPath);
        return false;
    }

    CLevelUploader uploader(m_renderer, m_pTextures);
    m_vecRendererModels.clear();
    for (const SLevelModel& model : m_level.vecModels)
    {
        m_vecRendererModels.push_back(uploader.Add(model));
    }
    LogInfo("Level scene: {} textures, {} material slots without their texture", uploader.GetTextureCount(),
            uploader.GetMissingCount());
    UploadHelperModels();

    if (m_level.uSkyTextureId && m_pTextures != nullptr)
    {
        std::string strError;
        if (const auto image = toolkit::DecodeLevelTexture(*m_pTextures, *m_level.uSkyTextureId, strError))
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
    return true;
}

void CLevelScene::SetShowHidden(bool bShow)
{
    m_bShowHidden = bShow;
    UpdateInstances();
}

void CLevelScene::SetConvention(std::size_t uConvention)
{
    m_uConvention = uConvention % ROTATION_CONVENTIONS.size();
    UpdateInstances();
}

void CLevelScene::SetTerrainView(ETerrainView eView)
{
    m_eTerrainView = eView;
    ApplyTerrainView();
}

void CLevelScene::Render(const SFlyCamera& camera, int iWidth, int iHeight, float flTime) const
{
    gl::Viewport(0, 0, iWidth, iHeight);
    gl::ClearColor(PLAIN_BACKGROUND.flX, PLAIN_BACKGROUND.flY, PLAIN_BACKGROUND.flZ, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (iWidth <= 0 || iHeight <= 0)
    {
        return;
    }

    const SVector3& eye = camera.position;
    const SMatrix4 view = LookAt(eye, eye + camera.GetForward(), {0.0F, 0.0F, 1.0F});
    const float flAspect = static_cast<float>(iWidth) / static_cast<float>(iHeight);
    const SMatrix4 projection = Perspective(VERTICAL_FOV, flAspect, NEAR_PLANE, FAR_PLANE);

    const SFog fog = DrawBackground(camera, flAspect, flTime);
    // A fixed sun.
    const SVector3 light = Normalize({0.4F, 0.3F, 0.85F});
    const SMatrix4 viewProjection = Multiply(projection, view);
    m_renderer.Draw(viewProjection, light, m_eStyle, false, fog, m_bRelief);
    if (m_eTerrainView == ETerrainView::GRID)
    {
        m_renderer.DrawLines(viewProjection, TERRAIN_GRID_COLOR);
    }
}

SSceneHit CLevelScene::Inspect(const SRay& ray) const
{
    const bool bTerrain = m_eTerrainView != ETerrainView::OFF && m_terrainLook.has_value();
    std::optional<float> ground;
    if (bTerrain)
    {
        ground = HitMesh(m_terrainLook->surface, IDENTITY, ray);
    }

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

    SSceneHit hit;
    if (seen)
    {
        hit.seen = seen->second;
    }
    if (hidden)
    {
        hit.hidden = hidden->second;
    }
    if (ground)
    {
        hit.ground = ray.origin + ray.direction * *ground;
    }
    return hit;
}

std::string CLevelScene::DescribeGround(const SVector3& point) const
{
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
        const SMatrix4 transform =
            PlacementMatrix(placement.position, placement.rotation, placement.flScale, ROTATION_CONVENTIONS.front());
        if (HitMesh(m_level.vecModels[placement.uModel].mesh, transform, down))
        {
            strLaid += (strLaid.empty() ? "" : ", ") + m_level.vecModels[placement.uModel].strName;
        }
    }
    return std::format("surface at {:.1f} {:.1f} {:.1f}{}{}", point.flX, point.flY, point.flZ,
                       strLaid.empty() ? "" : ", lying there: ", strLaid);
}

SFog CLevelScene::DrawBackground(const SFlyCamera& camera, float flAspect, float flTime) const
{
    SFog fog;
    // The flat shaded view shows the shapes only.
    if (!m_bAtmosphere || m_eStyle == ERenderStyle::FLAT)
    {
        return fog;
    }
    const SVector3& eye = camera.position;
    if (m_level.fog)
    {
        fog = {m_level.fog->color, m_level.fog->flHalf * FOG_DISTANCE_PER_HALF, eye};
    }
    if (!m_level.fog && !m_level.sky)
    {
        return fog;
    }

    const SVector3 forward = camera.GetForward();
    const SVector3 right = Normalize(Cross(forward, {0.0F, 0.0F, 1.0F}));
    const float flHalfHeight = std::tan(VERTICAL_FOV * 0.5F);

    SSkyView sky{};
    sky.forward = forward;
    sky.right = right * (flHalfHeight * flAspect);
    sky.up = Cross(right, forward) * flHalfHeight;
    sky.horizonColor = m_level.fog ? m_level.fog->color : PLAIN_BACKGROUND;
    if (m_level.sky && m_level.sky->flScale > 0.0F)
    {
        const SLevelSky& values = *m_level.sky;
        sky.uTexture = m_uSkyTexture;
        sky.flHeight = values.flHeight;
        sky.flRepeat = SKY_REPEAT_PER_SCALE / values.flScale;
        const float flDrift = flTime * SKY_DRIFT_PER_WIND;
        sky.offset = {eye.flX + values.wind.flX * flDrift, eye.flY + values.wind.flY * flDrift};
        // Read as shares of the way from straight up down to the horizon.
        sky.flHazeFull = (1.0F - values.flFogFar) * SKY_HAZE_PER_FOG;
        sky.flHazeEnd = (1.0F - values.flFogNear) * SKY_HAZE_PER_FOG;
    }
    m_renderer.DrawSky(sky);
    return fog;
}

SFlyCamera CLevelScene::GetStartCamera(const std::string& strObject) const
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

    SFlyCamera camera;
    float flDistance = 0.0F;
    SVector3 target = {0.0F, 0.0F, 0.0F};
    if (pStart != nullptr)
    {
        target = pStart->position;
        flDistance = pStart->flScale * START_DISTANCE;
    }
    else if (!m_level.vecPlacements.empty())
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
        flDistance = OVERVIEW_DISTANCE;
    }
    camera.position = target - camera.GetForward() * flDistance;
    return camera;
}

void CLevelScene::ApplyTerrainView()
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

void CLevelScene::UploadDrapedObjects(CLevelUploader& uploader, const SMesh& surface, STerrainLook& look)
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

void CLevelScene::UploadTerrain(CLevelUploader& uploader)
{
    m_ground.reset();
    if (!m_level.terrain)
    {
        return;
    }
    std::string strError;
    if (const auto surface = BuildTerrainSurface(*m_level.terrain, strError))
    {
        STerrainLook look;
        look.vecModels.push_back(uploader.GetRenderer().AddModel(surface->mesh, {{TERRAIN_COLOR, NO_TEXTURE}}));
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

void CLevelScene::UploadHelperModels()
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
        const std::vector<SSurface> vecSurfaces(mesh.vecParts.size(), {HELPER_COLOR, NO_TEXTURE, HELPER_OPACITY});
        m_vecHelperModels[i] = m_renderer.AddModel(mesh, vecSurfaces);
    }
}

void CLevelScene::UpdateInstances()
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

std::string CLevelScene::DescribePlacement(std::size_t uPlacement) const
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

} // namespace amber
