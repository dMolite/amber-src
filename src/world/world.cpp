/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    world.cpp
 * Purpose: Placing the models of a level, laying the flat objects onto its
 *          terrain and finding what a ray meets, see world.hpp.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/world.hpp"

#include "core/log.hpp"
#include "formats/text.hpp"
#include "math/placement.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <string_view>

namespace amber
{

namespace
{

// Distance of the camera from the middle of a level it starts above.
constexpr float OVERVIEW_DISTANCE = 60.0F;
// How high the camera starts at least above the ground below it.
constexpr float GROUND_CLEARANCE = 10.0F;
// Name part of the flat objects which, by our interpretation, belong onto the
// terrain, and how thick one may be to count as flat.
constexpr std::string_view TERRAIN_OBJECT_PREFIX = "trnobj";
constexpr float FLAT_THICKNESS = 0.05F;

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

// Decodes the sky, builds the terrain surface, lays the flat objects onto it
// and makes the world. Nothing if pProgress is canceled.
std::optional<SPreparedWorld> FinishPreparing(SPreparedWorld data, SLevel level, formats::CProgress* pProgress)
{
    if (level.uSkyTextureId && data.pTextures != nullptr)
    {
        formats::BeginPart(pProgress, "Decoding the sky", 0);
        std::string strError;
        data.sky = toolkit::DecodeLevelTexture(*data.pTextures, *level.uSkyTextureId, strError);
        if (!data.sky)
        {
            LogWarning("Cannot decode the sky texture: {}", strError);
        }
    }
    std::optional<SMesh> surface;
    std::vector<bool> vecDraped;
    if (level.terrain)
    {
        std::string strError;
        if (std::optional<STerrainSurface> built = BuildTerrainSurface(*level.terrain, strError, pProgress))
        {
            data.draped = BuildDrapedModel(level, built->mesh, vecDraped, pProgress);
            data.vecTerrainLines = std::move(built->vecLines);
            surface = std::move(built->mesh);
        }
        else
        {
            LogWarning("No terrain surface: {}", strError);
            // Without a surface the middle height of the placements puts the
            // grid close to where most of them stand.
            std::vector<float> vecZ;
            vecZ.reserve(level.vecPlacements.size());
            for (const SLevelPlacement& placement : level.vecPlacements)
            {
                vecZ.push_back(placement.position.flZ);
            }
            data.vecTerrainLines = BuildTerrainGrid(*level.terrain, vecZ.empty() ? 0.0F : Median(vecZ));
        }
    }
    if (formats::IsCanceled(pProgress))
    {
        return std::nullopt;
    }
    data.upWorld = std::make_unique<CWorld>(std::move(level), std::move(surface), std::move(vecDraped));
    return data;
}

} // namespace

std::optional<SPreparedWorld> PrepareWorld(const std::string& strPath, formats::CProgress* pProgress)
{
    SPreparedWorld data;
    auto level = LoadLevel(strPath, data.upTextures);
    if (!level)
    {
        return std::nullopt;
    }
    data.pTextures = data.upTextures.get();
    data.strPath = strPath;
    return FinishPreparing(std::move(data), std::move(*level), pProgress);
}

std::optional<SPreparedWorld> PrepareWorld(const formats::CContainer& container, const std::string& strPath,
                                           const toolkit::SLevelTextures* pTextures, formats::CProgress* pProgress)
{
    SPreparedWorld data;
    auto level = LoadLevel(container, strPath, pTextures, pProgress);
    if (!level)
    {
        return std::nullopt;
    }
    data.pTextures = pTextures;
    data.strPath = strPath;
    return FinishPreparing(std::move(data), std::move(*level), pProgress);
}

CWorld::CWorld(SLevel level, std::optional<SMesh> surface, std::vector<bool> vecDraped)
    : m_level(std::move(level)), m_surface(std::move(surface)), m_vecDraped(std::move(vecDraped))
{
    if (m_surface)
    {
        m_ground.emplace(*m_surface);
    }
    m_vecModelBounds.reserve(m_level.vecModels.size());
    for (const SLevelModel& model : m_level.vecModels)
    {
        m_vecModelBounds.push_back(ComputeBounds(model.mesh.vecVertices));
    }
}

void CWorld::SetConvention(std::size_t uConvention)
{
    m_uConvention = uConvention % ROTATION_CONVENTIONS.size();
}

SMatrix4 CWorld::GetPlacementTransform(std::size_t uPlacement) const
{
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    return PlacementMatrix(placement.position, placement.rotation, placement.flScale,
                           ROTATION_CONVENTIONS[m_uConvention]);
}

bool CWorld::IsShown(std::size_t uPlacement, const SShownParts& shown) const
{
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    if (placement.bTrigger)
    {
        return shown.bTriggers;
    }
    return !placement.bHidden || shown.bHidden;
}

SWorldHit CWorld::Inspect(const SRay& ray, const SShownParts& shown) const
{
    const bool bTerrain = shown.bTerrain && m_surface.has_value();
    std::optional<float> ground;
    if (bTerrain)
    {
        ground = HitMesh(*m_surface, IDENTITY, ray);
    }

    std::optional<std::pair<float, std::size_t>> seen;
    std::optional<std::pair<float, std::size_t>> hidden;
    for (std::size_t i = 0; i < m_level.vecPlacements.size(); ++i)
    {
        const SLevelPlacement& placement = m_level.vecPlacements[i];
        // Objects laid onto the surface are found by the point on the surface.
        if (!IsShown(i, shown) || (bTerrain && IsDraped(i)))
        {
            continue;
        }
        const SMatrix4 transform = GetPlacementTransform(i);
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

    SWorldHit hit;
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

std::vector<std::size_t> CWorld::FindLaid(const SVector3& point) const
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

std::optional<std::size_t> CWorld::FindPlacement(std::size_t uPlacement) const
{
    const auto it = std::ranges::find(m_level.vecPlacements, uPlacement, &SLevelPlacement::uPlacement);
    if (it == m_level.vecPlacements.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(it - m_level.vecPlacements.begin());
}

std::string CWorld::DescribeGround(const SVector3& point) const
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

std::vector<SViewLine> CWorld::ProjectLinks(const SFlyCamera& camera,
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

std::optional<SViewCircle> CWorld::ProjectPlacement(const SFlyCamera& camera, std::size_t uPlacement,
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

SBounds CWorld::GetPlacementSphere(std::size_t uPlacement) const
{
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    const SBounds& bounds = m_vecModelBounds[placement.uModel];
    const SMatrix4 transform = GetPlacementTransform(uPlacement);
    return SBounds{TransformPoint(transform, bounds.center), bounds.flRadius * placement.flScale};
}

SFlyCamera CWorld::GetStartCamera(const std::string& strObject) const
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
    // Many placements may lie below the terrain, so that their middle does too:
    // the camera looks at the ground there and stays above the ground below it.
    const IGround* pGround = GetGround();
    if (const std::optional<float> flGround = pGround ? pGround->Find(target.flX, target.flY) : std::nullopt)
    {
        target.flZ = std::max(target.flZ, *flGround);
    }
    camera.position = target - camera.GetForward() * flDistance;
    const SVector3& eye = camera.position;
    if (const std::optional<float> flGround = pGround ? pGround->Find(eye.flX, eye.flY) : std::nullopt)
    {
        camera.position.flZ = std::max(eye.flZ, *flGround + GROUND_CLEARANCE);
    }
    return camera;
}

std::string CWorld::DescribePlacement(std::size_t uPlacement, const std::string& strName) const
{
    const SLevelPlacement& placement = m_level.vecPlacements[uPlacement];
    const SLevelModel& model = m_level.vecModels[placement.uModel];
    const SMatrix4 transform = GetPlacementTransform(uPlacement);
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
