/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world_renderer.cpp
 * Purpose: Drawing a world with its terrain, fog and sky, see
 *          world_renderer.hpp.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/world_renderer.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "math/placement.hpp"
#include "render/model_surfaces.hpp"
#include "render/render_state.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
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
constexpr SVector3 WIREFRAME_COLOR = {0.9F, 0.95F, 1.0F};
constexpr SVector3 COMPUTED_BOX_COLOR = {0.95F, 0.95F, 0.3F};
constexpr SVector3 HULL_COLOR = {1.0F, 0.35F, 0.2F};
// The extra points are corners of a box if they lie this close to them.
constexpr float HULL_CORNER_TOLERANCE = 0.001F;
// Length of the crosses at extra points that form no box, in units of the
// model before it is scaled; its largest coordinate is 1.
constexpr float HULL_CROSS_SIZE = 0.1F;
// Opacity of objects which are not drawn in the game, of trigger volumes and of
// the selection, see SWorldColors. Grey stays for surfaces whose texture is
// missing.
constexpr float HELPER_OPACITY = 0.35F;
constexpr float TRIGGER_OPACITY = 0.3F;
constexpr float SELECTION_OPACITY = 0.5F;
// Weak, as the camera looks through it from inside.
constexpr float ENTERED_OPACITY = 0.2F;
constexpr std::size_t NO_MODEL = static_cast<std::size_t>(-1);
constexpr SVector3 TERRAIN_COLOR = {0.42F, 0.40F, 0.28F};

} // namespace

bool CWorldRenderer::Load(const formats::CContainer& container, const std::string& strPath,
                          const toolkit::SLevelTextures* pTextures)
{
    auto data = PrepareWorld(container, strPath, pTextures);
    if (!data || !BeginUpload(std::move(*data)))
    {
        return false;
    }
    while (!UploadNext())
    {
    }
    return true;
}

bool CWorldRenderer::BeginUpload(SPreparedWorld data)
{
    if (!data.upWorld || data.upWorld->GetLevel().vecPlacements.empty())
    {
        LogError("'{}' has no placements", data.strPath);
        return false;
    }
    m_bGroundPending = true;
    // A renderer from the scene before keeps its shaders.
    if (!m_upRenderer->IsCreated() && !m_upRenderer->Create())
    {
        return false;
    }
    m_uTerrainLines = m_upRenderer->AddLineSet();
    m_uBoxLines = m_upRenderer->AddLineSet();
    m_upTextures = std::move(data.upTextures);
    m_pTextures = data.pTextures;
    m_upWorld = std::move(data.upWorld);
    m_pending = std::move(data);
    m_textureCache.emplace(*m_upRenderer, m_pTextures);
    m_vecRendererModels.clear();
    m_vecRendererModels.reserve(m_upWorld->GetLevel().vecModels.size());

    // Every model with a placement that is not drawn gets a helper copy, and
    // one in the color of triggers if a trigger shows it.
    std::vector<bool> vecHasHidden(m_upWorld->GetLevel().vecModels.size(), false);
    std::vector<bool> vecHasTrigger(m_upWorld->GetLevel().vecModels.size(), false);
    for (const SLevelPlacement& placement : m_upWorld->GetLevel().vecPlacements)
    {
        vecHasHidden[placement.uModel] = vecHasHidden[placement.uModel] || (placement.bHidden && !placement.bTrigger);
        vecHasTrigger[placement.uModel] = vecHasTrigger[placement.uModel] || placement.bTrigger;
    }
    m_vecHelperModels.assign(m_upWorld->GetLevel().vecModels.size(), NO_MODEL);
    m_vecTriggerModels.assign(m_upWorld->GetLevel().vecModels.size(), NO_MODEL);
    m_vecHelperQueue.clear();
    for (std::size_t i = 0; i < m_upWorld->GetLevel().vecModels.size(); ++i)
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
    m_vecModelBoxes.clear();
    m_vecModelBoxes.reserve(m_upWorld->GetLevel().vecModels.size());
    m_vecHullBoxes.clear();
    m_vecHullBoxes.reserve(m_upWorld->GetLevel().vecModels.size());
    for (const SLevelModel& model : m_upWorld->GetLevel().vecModels)
    {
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
        for (const SLevelModel& model : m_upWorld->GetLevel().vecModels)
        {
            AddSlots(model.vecSlots);
        }
        if (m_pending && m_pending->terrainObjects)
        {
            AddSlots(m_pending->terrainObjects->model.vecSlots);
        }
    }
    m_uUploadsDone = 0;
    m_uUploadCount = m_vecTextureOrder.size() + m_upWorld->GetLevel().vecModels.size() + m_vecHelperQueue.size() + 1;
    if (!m_vecTextureOrder.empty())
    {
        m_bStopDecoding = false;
        m_decoder = std::thread([this] { DecodeTextures(); });
    }
    return true;
}

CWorldRenderer::CWorldRenderer(std::unique_ptr<CSceneRenderer> upRenderer) : m_upRenderer(std::move(upRenderer))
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

CWorldRenderer::~CWorldRenderer()
{
    StopDecoding();
}

std::unique_ptr<CSceneRenderer> CWorldRenderer::TakeRenderer()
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

void CWorldRenderer::StopDecoding()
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

void CWorldRenderer::DecodeTextures()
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

bool CWorldRenderer::UploadNext()
{
    if (!m_textureCache)
    {
        return true;
    }
    // The textures, the models, their helper copies, then the rest at once.
    const std::size_t uTextures = m_vecTextureOrder.size();
    const std::size_t uModels = m_upWorld->GetLevel().vecModels.size();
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
        const SLevelModel& model = m_upWorld->GetLevel().vecModels[uIndex - uTextures];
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

void CWorldRenderer::FinishUpload()
{
    const CStopwatch finishTime;
    if (m_textureCache)
    {
        LogInfo("World: {} textures, {} material slots without their texture", m_textureCache->GetTextureCount(),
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
    LogDebug("World: sky, terrain and placements handed over in {:.1f} ms", finishTime.GetMilliseconds());
}

SViewAbilities CWorldRenderer::GetAbilities() const
{
    return {.bTextures = m_pTextures != nullptr && m_pTextures->finder,
            .bTerrain = m_upWorld->HasTerrain(),
            .bSurface = m_upWorld->HasSurface()};
}

bool CWorldRenderer::SetSettings(const SViewSettings& settings)
{
    const SViewSettings possible = LimitView(settings, GetAbilities());
    if (possible == m_settings)
    {
        return false;
    }
    const SViewSettings before = std::exchange(m_settings, possible);
    if (before.eTerrainView != m_settings.eTerrainView)
    {
        m_bGroundPending = m_bGroundPending || before.eTerrainView == ETerrainView::OFF;
        ApplyTerrainView();
    }
    else if (before.bHidden != m_settings.bHidden || before.bTriggers != m_settings.bTriggers ||
             before.eBoxView != m_settings.eBoxView)
    {
        UpdateInstances();
    }
    return true;
}

void CWorldRenderer::SetColors(const SWorldColors& colors)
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
    for (const auto& [uKey, uModel] : m_enteredModels)
    {
        m_upRenderer->SetColor(uModel, colors.entered);
    }
    for (const auto* pModels : {&m_selectionModels, &m_laidSelectionModels})
    {
        for (const auto& [uKey, uModel] : *pModels)
        {
            m_upRenderer->SetColor(uModel, colors.selection);
        }
    }
}

void CWorldRenderer::SetConvention(std::size_t uConvention)
{
    m_upWorld->SetConvention(uConvention);
    UpdateInstances();
}

SDrawCounts CWorldRenderer::Render(const SFlyCamera& camera, int iWidth, int iHeight, float flTime) const
{
    SDrawCounts counts;
    const SVector3& eye = camera.position;
    if (m_settings.eTerrainView != ETerrainView::OFF && m_settings.eStyle != ERenderStyle::FLAT)
    {
        // Outside the surface the height of the eye counts as its height above
        // the ground.
        const CMeshHeights* pGround = m_upWorld->GetGround();
        const std::optional<float> ground = pGround != nullptr ? pGround->Find(eye.flX, eye.flY) : std::nullopt;
        m_upRenderer->UpdateGround(eye, eye.flZ - ground.value_or(0.0F), m_settings.eStyle, m_bGroundPending);
        m_bGroundPending = false;
    }
    ClearPicture(iWidth, iHeight, PLAIN_BACKGROUND);
    if (iWidth <= 0 || iHeight <= 0)
    {
        return counts;
    }

    const SMatrix4 view = LookAt(eye, eye + camera.GetForward(), {0.0F, 0.0F, 1.0F});
    const float flAspect = static_cast<float>(iWidth) / static_cast<float>(iHeight);
    const SMatrix4 projection = Perspective(camera.flVerticalFov, flAspect, NEAR_PLANE, FAR_PLANE);

    const SFog fog = DrawBackground(camera, flAspect, flTime, counts);
    // A fixed sun.
    const SVector3 light = Normalize({0.4F, 0.3F, 0.85F});
    const SMatrix4 viewProjection = Multiply(projection, view);
    counts += m_upRenderer->Draw(viewProjection, light, m_settings.eStyle, false, fog, m_settings.bRelief);
    if (m_settings.bWireframe)
    {
        counts += m_upRenderer->DrawEdges(viewProjection, WIREFRAME_COLOR);
    }
    if (m_settings.IsGridShown())
    {
        counts += m_upRenderer->DrawLines(m_uTerrainLines, viewProjection, TERRAIN_GRID_COLOR);
    }
    if (m_settings.eBoxView != EBoxView::OFF)
    {
        counts += m_upRenderer->DrawLines(m_uBoxLines, viewProjection,
                                          m_settings.eBoxView == EBoxView::HULL ? HULL_COLOR : COMPUTED_BOX_COLOR);
    }
    return counts;
}

void CWorldRenderer::SetSelected(std::optional<std::size_t> uPlacement)
{
    m_selected = uPlacement && *uPlacement < m_upWorld->GetLevel().vecPlacements.size() ? uPlacement : std::nullopt;
    UpdateSelection();
}

std::size_t CWorldRenderer::AddOverlayModel(const SMesh& mesh, const SVector3& color, float flOpacity)
{
    const std::vector<SSurface> vecSurfaces(mesh.vecParts.size(), {color, NO_TEXTURE, flOpacity});
    return m_upRenderer->AddModel(mesh, vecSurfaces, true);
}

void CWorldRenderer::SetEntered(std::vector<std::size_t> vecPlacements)
{
    if (vecPlacements == m_vecEntered)
    {
        return;
    }
    m_vecEntered = std::move(vecPlacements);
    UpdateEntered();
}

void CWorldRenderer::UpdateEntered()
{
    std::unordered_map<std::size_t, std::vector<SMatrix4>> transforms;
    for (const std::size_t uPlacement : m_vecEntered)
    {
        if (m_upWorld->IsShown(uPlacement, GetShown()))
        {
            transforms[m_upWorld->GetLevel().vecPlacements[uPlacement].uModel].push_back(
                m_upWorld->GetPlacementTransform(uPlacement));
        }
    }
    for (const auto& [uModel, vecTransforms] : transforms)
    {
        if (!m_enteredModels.contains(uModel))
        {
            m_enteredModels.emplace(uModel, AddOverlayModel(m_upWorld->GetLevel().vecModels[uModel].mesh,
                                                            m_colors.entered, ENTERED_OPACITY));
        }
    }
    // Also those left again, which then have no copy.
    for (const auto& [uModel, uRendererModel] : m_enteredModels)
    {
        m_upRenderer->SetInstances(uRendererModel, transforms[uModel]);
    }
}

void CWorldRenderer::UpdateSelection()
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
    const SLevelPlacement& placement = m_upWorld->GetLevel().vecPlacements[uPlacement];
    if (!m_upWorld->IsShown(uPlacement, GetShown()))
    {
        return;
    }
    const SMesh& mesh = m_upWorld->GetLevel().vecModels[placement.uModel].mesh;
    const bool bLaid = m_settings.eTerrainView != ETerrainView::OFF && m_upWorld->IsDraped(uPlacement) &&
                       m_upWorld->GetGround() != nullptr;
    if (bLaid)
    {
        // Laid onto the surface like the flat object, a little above it.
        auto it = m_laidSelectionModels.find(uPlacement);
        if (it == m_laidSelectionModels.end())
        {
            const SMatrix4 transform = PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                                                       ROTATION_CONVENTIONS.front());
            const std::vector<SDrapedInstance> vecInstance = {{transform, TERRAIN_OBJECT_LIFT}};
            it = m_laidSelectionModels
                     .emplace(uPlacement, AddOverlayModel(DrapeMesh(mesh, vecInstance, *m_upWorld->GetGround()),
                                                          m_colors.selection, SELECTION_OPACITY))
                     .first;
        }
        m_shownSelection = it->second;
        m_upRenderer->SetInstances(it->second, {IDENTITY});
        return;
    }
    auto it = m_selectionModels.find(placement.uModel);
    if (it == m_selectionModels.end())
    {
        it = m_selectionModels.emplace(placement.uModel, AddOverlayModel(mesh, m_colors.selection, SELECTION_OPACITY))
                 .first;
    }
    m_shownSelection = it->second;
    m_upRenderer->SetInstances(it->second, {m_upWorld->GetPlacementTransform(uPlacement)});
}

SFog CWorldRenderer::DrawBackground(const SFlyCamera& camera, float flAspect, float flTime, SDrawCounts& counts) const
{
    SFog fog;
    const SLevel& level = m_upWorld->GetLevel();
    const SLevelFog* pFog = level.fog && m_settings.bFog ? &*level.fog : nullptr;
    const SLevelSky* pSky = level.sky && m_settings.bSky ? &*level.sky : nullptr;
    // The flat shaded view shows the shapes only.
    if ((pFog == nullptr && pSky == nullptr) || m_settings.eStyle == ERenderStyle::FLAT)
    {
        return fog;
    }
    const SVector3& eye = camera.position;
    if (pFog != nullptr)
    {
        fog = {pFog->color, pFog->flHalf * FOG_DISTANCE_PER_HALF, eye};
    }

    const SVector3 forward = camera.GetForward();
    const SVector3 right = Normalize(Cross(forward, {0.0F, 0.0F, 1.0F}));
    const float flHalfHeight = std::tan(camera.flVerticalFov * 0.5F);

    SSkyView sky{};
    sky.forward = forward;
    sky.right = right * (flHalfHeight * flAspect);
    sky.up = Cross(right, forward) * flHalfHeight;
    // With the fog off the clouds keep its haze.
    sky.horizonColor = level.fog ? level.fog->color : PLAIN_BACKGROUND;
    if (pSky != nullptr && pSky->flScale > 0.0F)
    {
        sky.uTexture = m_uSkyTexture;
        sky.flHeight = pSky->flHeight;
        sky.flRepeat = SKY_REPEAT_PER_SCALE / pSky->flScale;
        const float flDrift = flTime * SKY_DRIFT_PER_WIND;
        sky.offset = {eye.flX + pSky->wind.flX * flDrift, eye.flY + pSky->wind.flY * flDrift};
        // Read as shares of the way from straight up down to the horizon.
        sky.flHazeFull = (1.0F - pSky->flFogFar) * SKY_HAZE_PER_FOG;
        sky.flHazeEnd = (1.0F - pSky->flFogNear) * SKY_HAZE_PER_FOG;
    }
    counts += m_upRenderer->DrawSky(sky);
    return fog;
}

std::optional<SBounds> CWorldRenderer::GetSelectedSphere() const
{
    if (!m_selected)
    {
        return std::nullopt;
    }
    return m_upWorld->GetPlacementSphere(*m_selected);
}

void CWorldRenderer::ApplyTerrainView()
{
    if (m_surfaceModel)
    {
        // The surface stays under the grid, so that its lines are readable.
        const bool bShown = m_settings.eTerrainView != ETerrainView::OFF;
        m_upRenderer->SetInstances(*m_surfaceModel, bShown ? std::vector<SMatrix4>{IDENTITY} : std::vector<SMatrix4>{});
    }
    // The laid objects replace their flat copies.
    UpdateInstances();
}

void CWorldRenderer::UploadTerrain()
{
    m_surfaceModel.reset();
    if (!m_upWorld->HasTerrain() || !m_pending)
    {
        return;
    }
    const SPreparedWorld& data = *m_pending;
    // The grid lies on the surface, or is flat without one.
    m_upRenderer->SetLines(m_uTerrainLines, data.vecTerrainLines);
    if (const SMesh* pSurface = m_upWorld->GetSurface())
    {
        m_surfaceModel = m_upRenderer->AddModel(*pSurface, {{.color = TERRAIN_COLOR, .bGround = true}});
        std::size_t uLaid = 0;
        if (data.terrainObjects && m_textureCache)
        {
            const STerrainObjects& objects = *data.terrainObjects;
            const formats::STerrain& terrain = *m_upWorld->GetLevel().terrain;
            m_upRenderer->SetGround(objects.model.mesh, MakeSurfaces(objects.model, *m_textureCache),
                                    objects.vecObjects, {terrain.flMinX, terrain.flMinY}, terrain.flWidth);
            uLaid = objects.vecObjects.size();
        }
        LogInfo("Terrain surface: {} triangles, {} flat objects drawn onto it", pSurface->vecVertices.size() / 3,
                uLaid);
    }
}

void CWorldRenderer::UploadHelperModel(const SHelperCopy& copy)
{
    const SMesh& mesh = m_upWorld->GetLevel().vecModels[copy.uModel].mesh;
    const SSurface surface = copy.bTrigger ? SSurface{m_colors.trigger, NO_TEXTURE, TRIGGER_OPACITY}
                                           : SSurface{m_colors.hidden, NO_TEXTURE, HELPER_OPACITY};
    const std::vector<SSurface> vecSurfaces(mesh.vecParts.size(), surface);
    (copy.bTrigger ? m_vecTriggerModels : m_vecHelperModels)[copy.uModel] = m_upRenderer->AddModel(mesh, vecSurfaces);
}

void CWorldRenderer::UpdateInstances()
{
    std::vector<std::vector<SMatrix4>> vecTransforms(m_upWorld->GetLevel().vecModels.size());
    std::vector<std::vector<SMatrix4>> vecHelperTransforms(m_upWorld->GetLevel().vecModels.size());
    std::vector<std::vector<SMatrix4>> vecTriggerTransforms(m_upWorld->GetLevel().vecModels.size());
    std::vector<SVector3> vecBoxLines;
    const SShownParts shown = GetShown();
    m_uShownPlacements = 0;
    for (std::size_t uPlacement = 0; uPlacement < m_upWorld->GetLevel().vecPlacements.size(); ++uPlacement)
    {
        if (!m_upWorld->IsShown(uPlacement, shown))
        {
            continue;
        }
        const SLevelPlacement& placement = m_upWorld->GetLevel().vecPlacements[uPlacement];
        const SMatrix4 transform = m_upWorld->GetPlacementTransform(uPlacement);
        // A flat object laid onto the surface keeps its box where it is placed.
        AppendBox(placement.uModel, transform, vecBoxLines);
        if (m_settings.eTerrainView != ETerrainView::OFF && m_upWorld->IsDraped(uPlacement))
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
    UpdateEntered();
}

void CWorldRenderer::AppendBox(std::size_t uModel, const SMatrix4& transform, std::vector<SVector3>& vecLines) const
{
    switch (m_settings.eBoxView)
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
                AppendCrosses(m_upWorld->GetLevel().vecModels[uModel].vecHull, HULL_CROSS_SIZE, transform, vecLines);
            }
            break;
    }
}

} // namespace amber
