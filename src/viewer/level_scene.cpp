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
#include "core/stopwatch.hpp"
#include "formats/text.hpp"
#include "math/placement.hpp"
#include "render/model_surfaces.hpp"
#include "render/render_state.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <limits>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace amber
{

namespace
{

constexpr float NEAR_PLANE = 0.3F;
// Decoded textures that wait for the upload, at most.
constexpr std::size_t MAX_DECODED = 8;
// How long UploadNext waits for the next decoded texture.
constexpr std::chrono::milliseconds DECODE_WAIT{2};
constexpr float FAR_PLANE = 12000.0F;
// A framed object fills this part of the height of the view.
constexpr float FRAME_PART = 0.5F;
// But the camera comes no nearer to its middle than this.
constexpr float MIN_FRAME_DISTANCE = 2.0F;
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
constexpr SVector3 COMPUTED_BOX_COLOR = {0.95F, 0.95F, 0.3F};
constexpr SVector3 HULL_COLOR = {1.0F, 0.35F, 0.2F};
// The extra points are corners of a box if they lie this close to them.
constexpr float HULL_CORNER_TOLERANCE = 0.001F;
// Length of the crosses at extra points that form no box, in units of the
// model before it is scaled; its largest coordinate is 1.
constexpr float HULL_CROSS_SIZE = 0.1F;
// Opacity of objects which are not drawn in the game, of trigger volumes and of
// the selection, see SLevelColors. Grey stays for surfaces whose texture is
// missing.
constexpr float HELPER_OPACITY = 0.35F;
constexpr float TRIGGER_OPACITY = 0.3F;
constexpr float SELECTION_OPACITY = 0.5F;
constexpr std::size_t NO_MODEL = static_cast<std::size_t>(-1);
constexpr SVector3 TERRAIN_COLOR = {0.42F, 0.40F, 0.28F};
// Name part of the flat objects which, by our interpretation, belong onto the
// terrain, and how thick one may be to count as flat.
constexpr std::string_view TERRAIN_OBJECT_PREFIX = "trnobj";
constexpr float FLAT_THICKNESS = 0.05F;
// Height of these objects above the surface. What covers what is decided by the
// order of drawing, not by this.
constexpr float TERRAIN_OBJECT_LIFT = 0.01F;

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

// Lays the flat terrain objects of the level onto the surface, as one model.
// Marks in vecDraped which placements they are. Nothing if there are none or
// pProgress is canceled.
std::optional<SLevelModel> BuildDrapedModel(const SLevel& level, const SMesh& surface, std::vector<bool>& vecDraped,
                                            formats::CProgress* pProgress)
{
    struct SFlatObject
    {
        std::size_t uPlacement;
        SMatrix4 transform;
        float flArea;
    };
    std::vector<SFlatObject> vecObjects;
    for (std::size_t i = 0; i < level.vecPlacements.size(); ++i)
    {
        const SLevelPlacement& placement = level.vecPlacements[i];
        const SLevelModel& model = level.vecModels[placement.uModel];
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
    std::vector<std::optional<std::uint32_t>> vecFirstSlots(level.vecModels.size());
    vecDraped.assign(level.vecPlacements.size(), false);
    formats::BeginPart(pProgress, "Finding the heights of the terrain", 0);
    const CMeshHeights ground(surface);
    formats::BeginPart(pProgress, "Laying the flat objects onto the terrain", vecObjects.size());
    std::size_t uLaid = 0;
    for (const SFlatObject& object : vecObjects)
    {
        formats::SetDone(pProgress, uLaid++);
        if (formats::IsCanceled(pProgress))
        {
            return std::nullopt;
        }
        vecDraped[object.uPlacement] = true;
        const std::size_t uModel = level.vecPlacements[object.uPlacement].uModel;
        const SLevelModel& model = level.vecModels[uModel];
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
    if (overlay.mesh.vecVertices.empty())
    {
        return std::nullopt;
    }
    return overlay;
}

} // namespace

std::optional<SLevelSceneData> CLevelScene::Prepare(const std::string& strPath, formats::CProgress* pProgress)
{
    SLevelSceneData data;
    auto level = LoadLevel(strPath, data.upTextures);
    if (!level)
    {
        return std::nullopt;
    }
    data.pTextures = data.upTextures.get();
    data.strPath = strPath;
    data.level = std::move(*level);
    if (data.level.uSkyTextureId && data.pTextures != nullptr)
    {
        std::string strError;
        data.sky = toolkit::DecodeLevelTexture(*data.pTextures, *data.level.uSkyTextureId, strError);
        if (!data.sky)
        {
            LogWarning("Cannot decode the sky texture: {}", strError);
        }
    }
    PrepareTerrain(data, pProgress);
    if (formats::IsCanceled(pProgress))
    {
        return std::nullopt;
    }
    return data;
}

std::optional<SLevelSceneData> CLevelScene::Prepare(const formats::CContainer& container, const std::string& strPath,
                                                    const toolkit::SLevelTextures* pTextures,
                                                    formats::CProgress* pProgress)
{
    SLevelSceneData data;
    auto level = LoadLevel(container, strPath, pTextures, pProgress);
    if (!level)
    {
        return std::nullopt;
    }
    data.pTextures = pTextures;
    data.strPath = strPath;
    data.level = std::move(*level);
    if (data.level.uSkyTextureId && data.pTextures != nullptr)
    {
        formats::BeginPart(pProgress, "Decoding the sky", 0);
        std::string strError;
        data.sky = toolkit::DecodeLevelTexture(*data.pTextures, *data.level.uSkyTextureId, strError);
        if (!data.sky)
        {
            LogWarning("Cannot decode the sky texture: {}", strError);
        }
    }
    PrepareTerrain(data, pProgress);
    if (formats::IsCanceled(pProgress))
    {
        return std::nullopt;
    }
    return data;
}

bool CLevelScene::Load(const formats::CContainer& container, const std::string& strPath,
                       const toolkit::SLevelTextures* pTextures)
{
    auto data = Prepare(container, strPath, pTextures);
    if (!data || !BeginUpload(std::move(*data)))
    {
        return false;
    }
    while (!UploadNext())
    {
    }
    return true;
}

bool CLevelScene::BeginUpload(SLevelSceneData data)
{
    if (data.level.vecPlacements.empty())
    {
        LogError("'{}' has no placements", data.strPath);
        return false;
    }
    // A renderer from the scene before keeps its shaders.
    if (!m_upRenderer->IsCreated() && !m_upRenderer->Create())
    {
        return false;
    }
    m_uTerrainLines = m_upRenderer->AddLineSet();
    m_uBoxLines = m_upRenderer->AddLineSet();
    m_upTextures = std::move(data.upTextures);
    m_pTextures = data.pTextures;
    // Without textures the models are shown flat shaded.
    if (m_pTextures == nullptr || !m_pTextures->finder)
    {
        m_eStyle = ERenderStyle::FLAT;
    }
    m_level = std::move(data.level);
    m_pending = std::move(data);
    m_textureCache.emplace(*m_upRenderer, m_pTextures);
    m_vecRendererModels.clear();
    m_vecRendererModels.reserve(m_level.vecModels.size());

    // Every model with a placement that is not drawn gets a helper copy, and
    // one in the color of triggers if a trigger shows it.
    std::vector<bool> vecHasHidden(m_level.vecModels.size(), false);
    std::vector<bool> vecHasTrigger(m_level.vecModels.size(), false);
    for (const SLevelPlacement& placement : m_level.vecPlacements)
    {
        vecHasHidden[placement.uModel] = vecHasHidden[placement.uModel] || (placement.bHidden && !placement.bTrigger);
        vecHasTrigger[placement.uModel] = vecHasTrigger[placement.uModel] || placement.bTrigger;
    }
    m_vecHelperModels.assign(m_level.vecModels.size(), NO_MODEL);
    m_vecTriggerModels.assign(m_level.vecModels.size(), NO_MODEL);
    m_vecHelperQueue.clear();
    for (std::size_t i = 0; i < m_level.vecModels.size(); ++i)
    {
        if (vecHasHidden[i])
        {
            m_vecHelperQueue.push_back({i, false});
        }
        if (vecHasTrigger[i])
        {
            m_vecHelperQueue.push_back({i, true});
        }
    }
    m_vecModelBounds.clear();
    m_vecModelBounds.reserve(m_level.vecModels.size());
    m_vecModelBoxes.clear();
    m_vecModelBoxes.reserve(m_level.vecModels.size());
    m_vecHullBoxes.clear();
    m_vecHullBoxes.reserve(m_level.vecModels.size());
    for (const SLevelModel& model : m_level.vecModels)
    {
        m_vecModelBounds.push_back(ComputeBounds(model.mesh.vecVertices));
        m_vecModelBoxes.push_back(ComputeBox(model.mesh.vecVertices));
        m_vecHullBoxes.push_back(FindCornerBox(model.vecHull, HULL_CORNER_TOLERANCE));
    }
    // Every texture once, in the order the models and the flat terrain
    // objects use them.
    StopDecoding();
    m_vecTextureOrder.clear();
    if (m_pTextures != nullptr)
    {
        std::unordered_set<std::uint32_t> seen;
        const auto AddSlots = [&](const std::vector<SLevelSlot>& vecSlots)
        {
            for (const SLevelSlot& slot : vecSlots)
            {
                if (slot.uTextureId && seen.insert(*slot.uTextureId).second)
                {
                    m_vecTextureOrder.push_back(*slot.uTextureId);
                }
            }
        };
        for (const SLevelModel& model : m_level.vecModels)
        {
            AddSlots(model.vecSlots);
        }
        if (m_pending && m_pending->draped)
        {
            AddSlots(m_pending->draped->vecSlots);
        }
    }
    m_uUploadsDone = 0;
    m_uUploadCount = m_vecTextureOrder.size() + m_level.vecModels.size() + m_vecHelperQueue.size() + 1;
    if (!m_vecTextureOrder.empty())
    {
        m_bStopDecoding = false;
        m_decoder = std::thread([this] { DecodeTextures(); });
    }
    return true;
}

CLevelScene::CLevelScene(std::unique_ptr<CSceneRenderer> upRenderer) : m_upRenderer(std::move(upRenderer))
{
    if (m_upRenderer)
    {
        m_upRenderer->Clear();
    }
    else
    {
        m_upRenderer = std::make_unique<CSceneRenderer>();
    }
}

CLevelScene::~CLevelScene()
{
    StopDecoding();
}

std::unique_ptr<CSceneRenderer> CLevelScene::TakeRenderer()
{
    StopDecoding();
    // The texture cache and the selection copies refer to the renderer.
    m_textureCache.reset();
    m_selectionModels.clear();
    m_laidSelectionModels.clear();
    m_shownSelection.reset();
    if (m_upRenderer)
    {
        m_upRenderer->Clear();
    }
    return std::move(m_upRenderer);
}

void CLevelScene::StopDecoding()
{
    if (!m_decoder.joinable())
    {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_decodedMutex);
        m_bStopDecoding = true;
    }
    m_decodedChanged.notify_all();
    m_decoder.join();
    m_decoded.clear();
}

void CLevelScene::DecodeTextures()
{
    for (const std::uint32_t uTextureId : m_vecTextureOrder)
    {
        SDecodedTexture decoded;
        decoded.uTextureId = uTextureId;
        decoded.image = toolkit::DecodeLevelTexture(*m_pTextures, uTextureId, decoded.strError);
        std::unique_lock<std::mutex> lock(m_decodedMutex);
        m_decodedChanged.wait(lock, [this] { return m_bStopDecoding || m_decoded.size() < MAX_DECODED; });
        if (m_bStopDecoding)
        {
            return;
        }
        m_decoded.push_back(std::move(decoded));
        lock.unlock();
        m_decodedChanged.notify_all();
    }
}

bool CLevelScene::UploadNext()
{
    if (!m_textureCache)
    {
        return true;
    }
    // The textures, the models, their helper copies, then the rest at once.
    const std::size_t uTextures = m_vecTextureOrder.size();
    const std::size_t uModels = m_level.vecModels.size();
    const std::size_t uIndex = m_uUploadsDone;
    if (uIndex < uTextures)
    {
        std::unique_lock<std::mutex> lock(m_decodedMutex);
        if (!m_decodedChanged.wait_for(lock, DECODE_WAIT, [this] { return !m_decoded.empty(); }))
        {
            return false;
        }
        SDecodedTexture decoded = std::move(m_decoded.front());
        m_decoded.pop_front();
        lock.unlock();
        m_decodedChanged.notify_all();
        m_textureCache->AddDecoded(decoded.uTextureId, decoded.image ? &*decoded.image : nullptr, decoded.strError);
        if (uIndex + 1 == uTextures)
        {
            StopDecoding();
        }
    }
    else if (uIndex - uTextures < uModels)
    {
        const SLevelModel& model = m_level.vecModels[uIndex - uTextures];
        m_vecRendererModels.push_back(m_upRenderer->AddModel(model.mesh, MakeSurfaces(model, *m_textureCache)));
    }
    else if (uIndex - uTextures - uModels < m_vecHelperQueue.size())
    {
        UploadHelperModel(m_vecHelperQueue[uIndex - uTextures - uModels]);
    }
    else
    {
        FinishUpload();
        ++m_uUploadsDone;
        return true;
    }
    ++m_uUploadsDone;
    return false;
}

void CLevelScene::FinishUpload()
{
    const CStopwatch finishTime;
    if (m_textureCache)
    {
        LogInfo("Level scene: {} textures, {} material slots without their texture", m_textureCache->GetTextureCount(),
                m_textureCache->GetMissingCount());
    }
    if (m_pending && m_pending->sky)
    {
        m_uSkyTexture = m_upRenderer->AddTexture(*m_pending->sky);
    }
    UploadTerrain();
    UpdateInstances();
    m_textureCache.reset();
    m_pending.reset();
    LogDebug("Level scene: sky, terrain and placements handed over in {:.1f} ms", finishTime.GetMilliseconds());
}

void CLevelScene::SetShowHidden(bool bShow)
{
    m_bShowHidden = bShow;
    UpdateInstances();
}

void CLevelScene::SetShowTriggers(bool bShow)
{
    m_bShowTriggers = bShow;
    UpdateInstances();
}

void CLevelScene::SetColors(const SLevelColors& colors)
{
    m_colors = colors;
    if (!m_upRenderer)
    {
        return;
    }
    // Copies not uploaded yet are no model, which the renderer skips.
    for (const std::size_t uModel : m_vecHelperModels)
    {
        m_upRenderer->SetColor(uModel, colors.hidden);
    }
    for (const std::size_t uModel : m_vecTriggerModels)
    {
        m_upRenderer->SetColor(uModel, colors.trigger);
    }
    for (const auto* pModels : {&m_selectionModels, &m_laidSelectionModels})
    {
        for (const auto& [uKey, uModel] : *pModels)
        {
            m_upRenderer->SetColor(uModel, colors.selection);
        }
    }
}

bool CLevelScene::IsShown(std::size_t uPlacement) const
{
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    if (placement.bTrigger)
    {
        return m_bShowTriggers;
    }
    return !placement.bHidden || m_bShowHidden;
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

void CLevelScene::SetBoxView(EBoxView eView)
{
    m_eBoxView = eView;
    UpdateInstances();
}

void CLevelScene::Render(const SFlyCamera& camera, int iWidth, int iHeight, float flTime) const
{
    ClearPicture(iWidth, iHeight, PLAIN_BACKGROUND);
    if (iWidth <= 0 || iHeight <= 0)
    {
        return;
    }

    const SVector3& eye = camera.position;
    const SMatrix4 view = LookAt(eye, eye + camera.GetForward(), {0.0F, 0.0F, 1.0F});
    const float flAspect = static_cast<float>(iWidth) / static_cast<float>(iHeight);
    const SMatrix4 projection = Perspective(camera.flVerticalFov, flAspect, NEAR_PLANE, FAR_PLANE);

    const SFog fog = DrawBackground(camera, flAspect, flTime);
    // A fixed sun.
    const SVector3 light = Normalize({0.4F, 0.3F, 0.85F});
    const SMatrix4 viewProjection = Multiply(projection, view);
    m_upRenderer->Draw(viewProjection, light, m_eStyle, false, fog, m_bRelief);
    if (m_eTerrainView == ETerrainView::GRID)
    {
        m_upRenderer->DrawLines(m_uTerrainLines, viewProjection, TERRAIN_GRID_COLOR);
    }
    if (m_eBoxView != EBoxView::OFF)
    {
        m_upRenderer->DrawLines(m_uBoxLines, viewProjection,
                                m_eBoxView == EBoxView::HULL ? HULL_COLOR : COMPUTED_BOX_COLOR);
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
    for (std::size_t i = 0; i < m_level.vecPlacements.size(); ++i)
    {
        const SLevelPlacement& placement = m_level.vecPlacements[i];
        // Objects laid onto the surface are found by the point on the surface.
        if (!IsShown(i) || (bTerrain && i < m_vecDraped.size() && m_vecDraped[i]))
        {
            continue;
        }
        const SMatrix4 transform = PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                   ROTATION_CONVENTIONS[m_uConvention]);
        const SBounds& bounds = m_vecModelBounds[placement.uModel];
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
        const std::vector<std::size_t> vecLaid = FindLaid(*hit.ground);
        if (!vecLaid.empty())
        {
            hit.laid = vecLaid.front();
        }
    }
    return hit;
}

std::vector<std::size_t> CLevelScene::FindLaid(const SVector3& point) const
{
    // As BuildDrapedModel orders them: smaller ones lie on top, and of equal
    // ones the later one.
    std::vector<std::pair<float, std::size_t>> vecFound;
    const SRay down = {{point.flX, point.flY, 100000.0F}, {0.0F, 0.0F, -1.0F}};
    for (std::size_t i = 0; i < m_vecDraped.size(); ++i)
    {
        if (!m_vecDraped[i])
        {
            continue;
        }
        const SLevelPlacement& placement = m_level.vecPlacements[i];
        const SMesh& mesh = m_level.vecModels[placement.uModel].mesh;
        const SMatrix4 transform =
            PlacementMatrix(placement.position, placement.rotation, placement.flScale, ROTATION_CONVENTIONS.front());
        if (!HitMesh(mesh, transform, down))
        {
            continue;
        }
        float flLowX = std::numeric_limits<float>::max();
        float flLowY = flLowX;
        float flHighX = std::numeric_limits<float>::lowest();
        float flHighY = flHighX;
        for (const SMeshVertex& vertex : mesh.vecVertices)
        {
            const SVector3 corner = TransformPoint(transform, vertex.position);
            flLowX = std::min(flLowX, corner.flX);
            flLowY = std::min(flLowY, corner.flY);
            flHighX = std::max(flHighX, corner.flX);
            flHighY = std::max(flHighY, corner.flY);
        }
        vecFound.emplace_back((flHighX - flLowX) * (flHighY - flLowY), i);
    }
    std::sort(vecFound.begin(), vecFound.end(), [](const auto& a, const auto& b)
              { return a.first != b.first ? a.first < b.first : a.second > b.second; });
    std::vector<std::size_t> vecLaid;
    vecLaid.reserve(vecFound.size());
    for (const auto& found : vecFound)
    {
        vecLaid.push_back(found.second);
    }
    return vecLaid;
}

void CLevelScene::SetSelected(std::optional<std::size_t> uPlacement)
{
    m_selected = uPlacement && *uPlacement < m_level.vecPlacements.size() ? uPlacement : std::nullopt;
    UpdateSelection();
}

std::optional<std::size_t> CLevelScene::FindPlacement(std::size_t uPlacement) const
{
    const auto it = std::ranges::find(m_level.vecPlacements, uPlacement, &SLevelPlacement::uPlacement);
    if (it == m_level.vecPlacements.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(it - m_level.vecPlacements.begin());
}

void CLevelScene::UpdateSelection()
{
    if (m_shownSelection)
    {
        m_upRenderer->SetInstances(*m_shownSelection, {});
        m_shownSelection.reset();
    }
    if (!m_selected)
    {
        return;
    }
    const std::size_t uPlacement = *m_selected;
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    if (!IsShown(uPlacement))
    {
        return;
    }
    const SMesh& mesh = m_level.vecModels[placement.uModel].mesh;
    const auto Add = [this](const SMesh& copy)
    {
        const std::vector<SSurface> vecSurfaces(copy.vecParts.size(),
                                                {m_colors.selection, NO_TEXTURE, SELECTION_OPACITY});
        return m_upRenderer->AddModel(copy, vecSurfaces, true);
    };
    const bool bLaid =
        m_eTerrainView != ETerrainView::OFF && uPlacement < m_vecDraped.size() && m_vecDraped[uPlacement] && m_ground;
    if (bLaid)
    {
        // Laid onto the surface like the flat object, a little above it.
        auto it = m_laidSelectionModels.find(uPlacement);
        if (it == m_laidSelectionModels.end())
        {
            const SMatrix4 transform = PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                       ROTATION_CONVENTIONS.front());
            const std::vector<SDrapedInstance> vecInstance = {{transform, TERRAIN_OBJECT_LIFT * 2.0F}};
            it = m_laidSelectionModels.emplace(uPlacement, Add(DrapeMesh(mesh, vecInstance, *m_ground))).first;
        }
        m_shownSelection = it->second;
        m_upRenderer->SetInstances(it->second, {IDENTITY});
        return;
    }
    auto it = m_selectionModels.find(placement.uModel);
    if (it == m_selectionModels.end())
    {
        it = m_selectionModels.emplace(placement.uModel, Add(mesh)).first;
    }
    m_shownSelection = it->second;
    m_upRenderer->SetInstances(it->second, {PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                            ROTATION_CONVENTIONS[m_uConvention])});
}

std::string CLevelScene::DescribeGround(const SVector3& point) const
{
    // The flat objects which lie on this point of the surface.
    std::string strLaid;
    for (const std::size_t uPlacement : FindLaid(point))
    {
        strLaid += (strLaid.empty() ? "" : ", ") + m_level.vecModels[m_level.vecPlacements[uPlacement].uModel].strName;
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
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);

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
    m_upRenderer->DrawSky(sky);
    return fog;
}

SRay CLevelScene::GetViewRay(const SFlyCamera& camera, float flX, float flY, float flAspect)
{
    const SVector3 forward = camera.GetForward();
    const SVector3 right = Normalize(Cross(forward, {0.0F, 0.0F, 1.0F}));
    const SVector3 up = Cross(right, forward);
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);
    const SVector3 direction = forward + right * (flX * flHalfHeight * flAspect) + up * (flY * flHalfHeight);
    return {camera.position, Normalize(direction)};
}

SViewCircle CLevelScene::ProjectSphere(const SFlyCamera& camera, const SVector3& center, float flRadius, float flAspect)
{
    // Nearer than this the sphere counts as behind the camera.
    constexpr float MIN_DEPTH = 0.01F;
    const SVector3 forward = camera.GetForward();
    const SVector3 right = Normalize(Cross(forward, {0.0F, 0.0F, 1.0F}));
    const SVector3 up = Cross(right, forward);
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);
    const SVector3 offset = center - camera.position;
    const float flDepth = Dot(offset, forward);
    SViewCircle circle;
    circle.flDistance = Length(offset);
    if (flDepth < MIN_DEPTH)
    {
        circle.flX = Dot(offset, right);
        circle.flY = Dot(offset, up);
        return circle;
    }
    circle.bInFront = true;
    circle.flX = Dot(offset, right) / (flDepth * flHalfHeight * flAspect);
    circle.flY = Dot(offset, up) / (flDepth * flHalfHeight);
    circle.flRadius = flRadius / (flDepth * flHalfHeight);
    return circle;
}

std::optional<SViewLine> CLevelScene::ProjectLine(const SFlyCamera& camera, const SVector3& from, const SVector3& to,
                                                  float flAspect)
{
    // Nearer than this a point counts as behind the camera.
    constexpr float MIN_DEPTH = 0.01F;
    const SVector3 forward = camera.GetForward();
    float flFrom = Dot(from - camera.position, forward);
    float flTo = Dot(to - camera.position, forward);
    if (flFrom < MIN_DEPTH && flTo < MIN_DEPTH)
    {
        return std::nullopt;
    }
    SVector3 start = from;
    SVector3 end = to;
    // Cuts the line where it passes the plane at MIN_DEPTH.
    if (flFrom < MIN_DEPTH)
    {
        start = from + (to - from) * ((MIN_DEPTH - flFrom) / (flTo - flFrom));
    }
    else if (flTo < MIN_DEPTH)
    {
        end = to + (from - to) * ((MIN_DEPTH - flTo) / (flFrom - flTo));
    }
    const SViewCircle first = ProjectSphere(camera, start, 0.0F, flAspect);
    const SViewCircle second = ProjectSphere(camera, end, 0.0F, flAspect);
    return SViewLine{first.flX, first.flY, second.flX, second.flY};
}

std::optional<SBounds> CLevelScene::GetSelectedSphere() const
{
    if (!m_selected)
    {
        return std::nullopt;
    }
    return GetPlacementSphere(*m_selected);
}

std::vector<SViewLine> CLevelScene::ProjectLinks(const SFlyCamera& camera,
                                                 const std::vector<std::pair<std::size_t, std::size_t>>& vecLinks,
                                                 float flAspect) const
{
    std::vector<SViewLine> vecLines;
    for (const auto& [uFrom, uTo] : vecLinks)
    {
        const std::optional<std::size_t> from = FindPlacement(uFrom);
        const std::optional<std::size_t> to = FindPlacement(uTo);
        if (!from || !to)
        {
            continue;
        }
        if (const auto line =
                ProjectLine(camera, GetPlacementSphere(*from).center, GetPlacementSphere(*to).center, flAspect))
        {
            vecLines.push_back(*line);
        }
    }
    return vecLines;
}

std::optional<SViewCircle> CLevelScene::ProjectPlacement(const SFlyCamera& camera, std::size_t uPlacement,
                                                         float flAspect) const
{
    const std::optional<std::size_t> found = FindPlacement(uPlacement);
    if (!found)
    {
        return std::nullopt;
    }
    const SBounds sphere = GetPlacementSphere(*found);
    const SViewCircle circle = ProjectSphere(camera, sphere.center, sphere.flRadius, flAspect);
    if (!circle.bInFront)
    {
        return std::nullopt;
    }
    return circle;
}

SBounds CLevelScene::GetPlacementSphere(std::size_t uPlacement) const
{
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    const SBounds& bounds = m_vecModelBounds[placement.uModel];
    const SMatrix4 transform =
        PlacementMatrix(placement.position, placement.rotation, placement.flScale, ROTATION_CONVENTIONS[m_uConvention]);
    return SBounds{TransformPoint(transform, bounds.center), bounds.flRadius * placement.flScale};
}

SFlyCamera CLevelScene::FrameSphere(SFlyCamera camera, const SBounds& sphere)
{
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);
    const float flDistance = std::max(sphere.flRadius / (flHalfHeight * FRAME_PART), MIN_FRAME_DISTANCE);
    camera.position = sphere.center - camera.GetForward() * flDistance;
    return camera;
}

SFlyCamera CLevelScene::FaceSphere(SFlyCamera camera, const SBounds& sphere)
{
    const SVector3 offset = sphere.center - camera.position;
    const float flHorizontal = std::hypot(offset.flX, offset.flY);
    // Standing in its middle the camera keeps looking where it looks.
    if (flHorizontal > 0.0F || offset.flZ != 0.0F)
    {
        // The inverse of SFlyCamera::GetForward.
        camera.flYaw = std::atan2(-offset.flX, offset.flY);
        camera.flPitch =
            std::clamp(std::atan2(offset.flZ, flHorizontal), -SFlyCamera::MAX_PITCH, SFlyCamera::MAX_PITCH);
    }
    return FrameSphere(camera, sphere);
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
    if (pStart != nullptr)
    {
        return FrameSphere(camera, GetPlacementSphere(static_cast<std::size_t>(pStart - m_level.vecPlacements.data())));
    }
    float flDistance = 0.0F;
    SVector3 target = {0.0F, 0.0F, 0.0F};
    if (!m_level.vecPlacements.empty())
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
            m_upRenderer->SetInstances(uModel, bShown ? std::vector<SMatrix4>{IDENTITY} : std::vector<SMatrix4>{});
        }
        if (bShown)
        {
            // The surface stays under the grid, so that its lines are readable.
            m_upRenderer->SetLines(m_uTerrainLines, m_terrainLook->vecLines);
        }
    }
    // The laid objects replace their flat copies.
    UpdateInstances();
}

void CLevelScene::PrepareTerrain(SLevelSceneData& data, formats::CProgress* pProgress)
{
    const SLevel& level = data.level;
    if (!level.terrain)
    {
        return;
    }
    std::string strError;
    data.surface = BuildTerrainSurface(*level.terrain, strError, pProgress);
    if (data.surface)
    {
        data.draped = BuildDrapedModel(level, data.surface->mesh, data.vecDraped, pProgress);
        return;
    }
    LogWarning("No terrain surface: {}", strError);
    // Without a surface the middle height of the placements puts the grid close
    // to where most of them stand.
    std::vector<float> vecZ;
    vecZ.reserve(level.vecPlacements.size());
    for (const SLevelPlacement& placement : level.vecPlacements)
    {
        vecZ.push_back(placement.position.flZ);
    }
    data.vecFlatGrid = BuildTerrainGrid(*level.terrain, vecZ.empty() ? 0.0F : Median(vecZ));
}

void CLevelScene::UploadTerrain()
{
    m_ground.reset();
    m_terrainLook.reset();
    if (!m_level.terrain || !m_pending)
    {
        return;
    }
    SLevelSceneData& data = *m_pending;
    m_vecDraped = std::move(data.vecDraped);
    if (data.surface)
    {
        STerrainLook look;
        look.vecModels.push_back(m_upRenderer->AddModel(data.surface->mesh, {{TERRAIN_COLOR, NO_TEXTURE}}));
        if (data.draped && m_textureCache)
        {
            look.vecModels.push_back(
                m_upRenderer->AddModel(data.draped->mesh, MakeSurfaces(*data.draped, *m_textureCache), true));
        }
        look.vecLines = std::move(data.surface->vecLines);
        look.surface = std::move(data.surface->mesh);
        LogInfo("Terrain surface: {} triangles, {} flat objects laid onto it", look.surface.vecVertices.size() / 3,
                std::count(m_vecDraped.begin(), m_vecDraped.end(), true));
        m_terrainLook = std::move(look);
        m_ground.emplace(m_terrainLook->surface);
        return;
    }
    m_upRenderer->SetLines(m_uTerrainLines, data.vecFlatGrid);
}

void CLevelScene::UploadHelperModel(const SHelperCopy& copy)
{
    const SMesh& mesh = m_level.vecModels[copy.uModel].mesh;
    const SSurface surface = copy.bTrigger ? SSurface{m_colors.trigger, NO_TEXTURE, TRIGGER_OPACITY}
                                           : SSurface{m_colors.hidden, NO_TEXTURE, HELPER_OPACITY};
    const std::vector<SSurface> vecSurfaces(mesh.vecParts.size(), surface);
    (copy.bTrigger ? m_vecTriggerModels : m_vecHelperModels)[copy.uModel] = m_upRenderer->AddModel(mesh, vecSurfaces);
}

void CLevelScene::UpdateInstances()
{
    std::vector<std::vector<SMatrix4>> vecTransforms(m_level.vecModels.size());
    std::vector<std::vector<SMatrix4>> vecHelperTransforms(m_level.vecModels.size());
    std::vector<std::vector<SMatrix4>> vecTriggerTransforms(m_level.vecModels.size());
    std::vector<SVector3> vecBoxLines;
    m_uShownPlacements = 0;
    for (std::size_t uPlacement = 0; uPlacement < m_level.vecPlacements.size(); ++uPlacement)
    {
        if (!IsShown(uPlacement))
        {
            continue;
        }
        const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
        const SMatrix4 transform = PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                   ROTATION_CONVENTIONS[m_uConvention]);
        // A flat object laid onto the surface keeps its box where it is placed.
        AppendBox(placement.uModel, transform, vecBoxLines);
        if (m_eTerrainView != ETerrainView::OFF && uPlacement < m_vecDraped.size() && m_vecDraped[uPlacement])
        {
            ++m_uShownPlacements;
            continue;
        }
        auto& vecTarget = placement.bTrigger  ? vecTriggerTransforms
                          : placement.bHidden ? vecHelperTransforms
                                              : vecTransforms;
        vecTarget[placement.uModel].push_back(transform);
        ++m_uShownPlacements;
    }
    for (std::size_t i = 0; i < vecTransforms.size(); ++i)
    {
        m_upRenderer->SetInstances(m_vecRendererModels[i], vecTransforms[i]);
        if (m_vecHelperModels[i] != NO_MODEL)
        {
            m_upRenderer->SetInstances(m_vecHelperModels[i], vecHelperTransforms[i]);
        }
        if (m_vecTriggerModels[i] != NO_MODEL)
        {
            m_upRenderer->SetInstances(m_vecTriggerModels[i], vecTriggerTransforms[i]);
        }
    }
    m_upRenderer->SetLines(m_uBoxLines, vecBoxLines);
    UpdateSelection();
}

void CLevelScene::AppendBox(std::size_t uModel, const SMatrix4& transform, std::vector<SVector3>& vecLines) const
{
    switch (m_eBoxView)
    {
        case EBoxView::OFF:
            break;
        case EBoxView::COMPUTED:
            AppendBoxEdges(m_vecModelBoxes[uModel], transform, vecLines);
            break;
        case EBoxView::HULL:
            if (const std::optional<SBox>& hull = m_vecHullBoxes[uModel])
            {
                AppendBoxEdges(*hull, transform, vecLines);
            }
            else
            {
                AppendCrosses(m_level.vecModels[uModel].vecHull, HULL_CROSS_SIZE, transform, vecLines);
            }
            break;
    }
}

std::string CLevelScene::DescribePlacement(std::size_t uPlacement, const std::string& strName) const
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
    std::string strText = strName.empty() ? std::format("{} (placement {})", model.strName, uPlacement)
                                          : std::format("{} (model {})", strName, model.strName);
    strText += std::format(" at {:.1f} {:.1f} {:.1f}, reaches from {:.1f} to {:.1f}", placement.position.flX,
                           placement.position.flY, placement.position.flZ, flLowest, flHighest);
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
