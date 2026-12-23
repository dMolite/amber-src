/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_renderer.cpp
 * Purpose: Shaders and drawing of the scene renderer, see scene_renderer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/scene_renderer.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "render/gl/gl_loader.hpp"
#include "render/render_state.hpp"
#include "shader_sources.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

namespace amber
{

namespace
{

constexpr SVector3 AMBER = {0.95F, 0.68F, 0.28F};

constexpr std::uint32_t VERTEX_BINDING = 0;
constexpr std::uint32_t INSTANCE_BINDING = 1;
constexpr std::uint32_t FIRST_MATRIX_LOCATION = 3;
// Units of the ground tiles and their index; 0 and 1 hold the texture and its
// relief.
constexpr std::uint32_t GROUND_TILES_UNIT = 2;
constexpr std::uint32_t GROUND_INDEX_UNIT = 3;

// Brings overlays and edges in front of what they lie on, by a few steps of the depth
// buffer and so at every distance.
constexpr float OVERLAY_OFFSET_SLOPE = -1.0F;
constexpr float OVERLAY_OFFSET_STEPS = -4.0F;

// The parts of an overlay mesh, joined by GroupOverlayParts: the vertices in
// the new order and one part per group, with the surface and clamping of its
// first part.
struct SJoinedParts
{
    std::vector<SMeshVertex> vecVertices;
    std::vector<SMeshPart> vecParts;
    std::vector<SSurface> vecSurfaces;
    std::vector<bool> vecClamped;
};

SJoinedParts JoinOverlayParts(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces,
                              const std::vector<bool>& vecClamped)
{
    const CStopwatch time;
    // Parts without vertices are left out.
    std::vector<std::size_t> vecUsed;
    std::vector<SBox> vecBoxes;
    std::vector<std::size_t> vecLooks;
    // One part of each look.
    std::vector<std::size_t> vecLookParts;
    for (std::size_t uPart = 0; uPart < mesh.vecParts.size(); ++uPart)
    {
        const SMeshPart& part = mesh.vecParts[uPart];
        if (part.uVertexCount == 0)
        {
            continue;
        }
        vecUsed.push_back(uPart);
        vecBoxes.push_back(ComputeBox(std::span(mesh.vecVertices).subspan(part.uFirstVertex, part.uVertexCount)));
        const SSurface& surface = vecSurfaces[uPart];
        const auto itLook = std::ranges::find_if(vecLookParts,
                                                 [&](std::size_t uOther)
                                                 {
                                                     const SSurface& other = vecSurfaces[uOther];
                                                     return other.uTexture == surface.uTexture &&
                                                            other.color == surface.color &&
                                                            other.flOpacity == surface.flOpacity &&
                                                            vecClamped[uOther] == vecClamped[uPart];
                                                 });
        vecLooks.push_back(static_cast<std::size_t>(itLook - vecLookParts.begin()));
        if (itLook == vecLookParts.end())
        {
            vecLookParts.push_back(uPart);
        }
    }

    SJoinedParts joined;
    joined.vecVertices.reserve(mesh.vecVertices.size());
    for (const std::vector<std::size_t>& vecGroup : GroupOverlayParts(vecBoxes, vecLooks))
    {
        const std::size_t uFirstVertex = joined.vecVertices.size();
        for (const std::size_t uIndex : vecGroup)
        {
            const SMeshPart& part = mesh.vecParts[vecUsed[uIndex]];
            const auto itFirst = mesh.vecVertices.begin() + static_cast<std::ptrdiff_t>(part.uFirstVertex);
            joined.vecVertices.insert(joined.vecVertices.end(), itFirst,
                                      itFirst + static_cast<std::ptrdiff_t>(part.uVertexCount));
        }
        const std::size_t uFront = vecUsed[vecGroup.front()];
        joined.vecParts.push_back({.uMaterialSlot = mesh.vecParts[uFront].uMaterialSlot,
                                   .uFirstVertex = uFirstVertex,
                                   .uVertexCount = joined.vecVertices.size() - uFirstVertex});
        joined.vecSurfaces.push_back(vecSurfaces[uFront]);
        joined.vecClamped.push_back(vecClamped[uFront]);
    }
    LogDebug("Scene: overlay of {} parts drawn as {} in {:.1f} ms to join", mesh.vecParts.size(),
             joined.vecParts.size(), time.GetMilliseconds());
    return joined;
}

template <typename TElement> std::span<const std::byte> AsBytes(const std::vector<TElement>& vecElements)
{
    return std::as_bytes(std::span(vecElements));
}

// From 0xRRGGBB to channels from 0 to 1.
SVector3 ToColor(std::uint32_t uRgb)
{
    constexpr float MAX_CHANNEL = 255.0F;
    return {static_cast<float>((uRgb >> 16U) & 0xFFU) / MAX_CHANNEL,
            static_cast<float>((uRgb >> 8U) & 0xFFU) / MAX_CHANNEL, static_cast<float>(uRgb & 0xFFU) / MAX_CHANNEL};
}

// Sets the uniform at iLocation unless it has the value already.
template <typename TValue>
void SetChanged(const CShaderProgram& program, int iLocation, const TValue& value, std::optional<TValue>& known)
{
    if (known != value)
    {
        program.Set(iLocation, value);
        known = value;
    }
}

} // namespace

CSceneRenderer::~CSceneRenderer()
{
    Clear();
}

bool CSceneRenderer::Create()
{
    if (!m_program.Create("scene", shaders::SCENE_VERT, shaders::SCENE_FRAG) ||
        !m_skyProgram.Create("scene sky", shaders::SKY_VERT, shaders::SKY_FRAG) ||
        !m_edgeProgram.Create("scene edges", shaders::SCENE_VERT, shaders::LINES_FRAG) ||
        !m_lineProgram.Create("scene lines", shaders::LINES_VERT, shaders::LINES_FRAG) || !m_groundTiles.Create())
    {
        m_program.Reset();
        m_skyProgram.Reset();
        return false;
    }
    // The same filtering as the textures themselves.
    m_clampSampler.Create(ETextureFilter::SMOOTH, ETextureWrap::CLAMP, "scene clamp");

    m_skyVertexArray.Create("scene sky");

    m_iViewProjectionLocation = m_program.GetLocation("uViewProjection");
    m_iLightLocation = m_program.GetLocation("uLightDirection");
    m_iColorLocation = m_program.GetLocation("uColor");
    m_iFlatLocation = m_program.GetLocation("uFlat");
    m_iTexturedLocation = m_program.GetLocation("uTextured");
    m_iColorsOnlyLocation = m_program.GetLocation("uColorsOnly");
    m_iFogColorLocation = m_program.GetLocation("uFogColor");
    m_iFogHalfLocation = m_program.GetLocation("uFogHalf");
    m_iEyeLocation = m_program.GetLocation("uEye");
    m_iReliefLocation = m_program.GetLocation("uRelief");
    m_iBlendedLocation = m_program.GetLocation("uBlended");
    m_iOpacityLocation = m_program.GetLocation("uOpacity");
    m_iGroundLocation = m_program.GetLocation("uGround");
    m_iGroundCornerLocation = m_program.GetLocation("uGroundCorner");
    m_iGroundWidthLocation = m_program.GetLocation("uGroundWidth");
    m_iGroundIndexSizeLocation = m_program.GetLocation("uGroundIndexSize");
    m_iGroundTileLocation = m_program.GetLocation("uGroundTile");

    m_skyLocations.iForward = m_skyProgram.GetLocation("uForward");
    m_skyLocations.iRight = m_skyProgram.GetLocation("uRight");
    m_skyLocations.iUp = m_skyProgram.GetLocation("uUp");
    m_skyLocations.iHorizonColor = m_skyProgram.GetLocation("uHorizonColor");
    m_skyLocations.iHeight = m_skyProgram.GetLocation("uHeight");
    m_skyLocations.iRepeat = m_skyProgram.GetLocation("uRepeat");
    m_skyLocations.iOffset = m_skyProgram.GetLocation("uOffset");
    m_skyLocations.iHaze = m_skyProgram.GetLocation("uHaze");
    m_skyLocations.iTextured = m_skyProgram.GetLocation("uTextured");

    m_iEdgeViewProjectionLocation = m_edgeProgram.GetLocation("uViewProjection");
    m_iEdgeColorLocation = m_edgeProgram.GetLocation("uColor");
    m_iLineViewProjectionLocation = m_lineProgram.GetLocation("uViewProjection");
    m_iLineColorLocation = m_lineProgram.GetLocation("uColor");
    return true;
}

void CSceneRenderer::Clear()
{
    // Deleting the vertex array that is bound while the program is in use
    // makes the driver build the shader again for the empty state. Released
    // first, nothing is in use.
    if (IsCreated())
    {
        CShaderProgram::Release();
        CVertexArray::Release();
    }
    m_vecModels.clear();
    m_vecSortedParts.clear();
    m_bPartsSorted = true;
    m_batch = SModel{};
    m_bBatchBuilt = false;
    m_vecLineSets.clear();
    m_groundTiles.Clear();
    m_vecTextures.clear();
    m_vecNormalTextures.clear();
    m_vecBlendedTextures.clear();
    m_vecTextureColors.clear();
}

std::size_t CSceneRenderer::AddTexture(const formats::SImage& image)
{
    CTexture& texture = m_vecTextures.emplace_back();
    texture.Create(image.uWidth, image.uHeight, image.vecRgba, ETextureFilter::SMOOTH, "scene texture");
    CTexture& normals = m_vecNormalTextures.emplace_back();
    if (!image.vecNormals.empty())
    {
        normals.Create(image.uWidth, image.uHeight, image.vecNormals, ETextureFilter::SMOOTH, "scene relief");
    }
    m_vecBlendedTextures.push_back(image.bBlended);
    m_vecTextureColors.push_back(ToColor(image.uColor));
    return m_vecTextures.size() - 1;
}

void CSceneRenderer::SetGround(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces,
                               std::span<const STerrainObject> objects, const SVector2& corner, float flWidth)
{
    m_groundTiles.Build(mesh, vecSurfaces, objects, corner, flWidth, GetTileTextures());
}

STileTextures CSceneRenderer::GetTileTextures() const
{
    return {m_vecTextures, m_vecBlendedTextures, m_vecTextureColors, m_clampSampler};
}

std::size_t CSceneRenderer::UpdateGround(const SVector3& eye, float flAboveGround, ERenderStyle eStyle, bool bAll)
{
    const STileTextures textures = GetTileTextures();
    const bool bRedrawn = m_groundTiles.SetColorsOnly(eStyle == ERenderStyle::COLORS, textures);
    return m_groundTiles.Update(eye, flAboveGround, bAll || bRedrawn, textures);
}

void CSceneRenderer::SetColor(std::size_t uModel, const SVector3& color)
{
    if (uModel >= m_vecModels.size())
    {
        return;
    }
    SModel& model = m_vecModels[uModel];
    for (SSurface& surface : model.vecSurfaces)
    {
        surface.color = color;
    }
    if (!model.bOverlay)
    {
        m_bBatchBuilt = false;
    }
}

void CSceneRenderer::CreateVertexArray(SModel& model, const std::vector<SMeshVertex>& vecVertices)
{
    model.vertices.Create(AsBytes(vecVertices), "scene vertices");
    CVertexArray& array = model.vertexArray;
    array.Create("scene model");
    array.SetBuffer(VERTEX_BINDING, model.vertices, sizeof(SMeshVertex));
    array.AddAttribute(0, 3, offsetof(SMeshVertex, position), VERTEX_BINDING);
    array.AddAttribute(1, 3, offsetof(SMeshVertex, normal), VERTEX_BINDING);
    array.AddAttribute(2, 2, offsetof(SMeshVertex, textureCoordinate), VERTEX_BINDING);
    // One attribute per column of the matrix, advancing once per instance.
    for (std::uint32_t uColumn = 0; uColumn < 4; ++uColumn)
    {
        array.AddAttribute(FIRST_MATRIX_LOCATION + uColumn, 4, std::size_t{uColumn} * 4 * sizeof(float),
                           INSTANCE_BINDING);
    }
    array.SetPerInstance(INSTANCE_BINDING);
}

std::size_t CSceneRenderer::AddModel(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces, bool bOverlay)
{
    SModel model;
    model.bOverlay = bOverlay;
    if (!mesh.vecVertices.empty() && vecSurfaces.size() == mesh.vecParts.size())
    {
        model.vecParts = mesh.vecParts;
        model.vecSurfaces = vecSurfaces;
        for (const SMeshPart& part : mesh.vecParts)
        {
            model.vecClamped.push_back(StaysInsideTexture(mesh, part));
        }
        const std::vector<SMeshVertex>* pVertices = &mesh.vecVertices;
        SJoinedParts joined;
        if (bOverlay)
        {
            joined = JoinOverlayParts(mesh, model.vecSurfaces, model.vecClamped);
            model.vecParts = std::move(joined.vecParts);
            model.vecSurfaces = std::move(joined.vecSurfaces);
            model.vecClamped = std::move(joined.vecClamped);
            pVertices = &joined.vecVertices;
        }

        CreateVertexArray(model, *pVertices);
        if (!bOverlay)
        {
            model.vecVertices = mesh.vecVertices;
            m_bBatchBuilt = false;
            for (std::size_t i = 0; i < model.vecParts.size(); ++i)
            {
                m_vecSortedParts.push_back({.uTexture = vecSurfaces[i].uTexture,
                                            .bClamped = model.vecClamped[i],
                                            .uModel = m_vecModels.size(),
                                            .uPart = i});
            }
            m_bPartsSorted = false;
        }
    }
    m_vecModels.push_back(std::move(model));
    return m_vecModels.size() - 1;
}

void CSceneRenderer::SetInstances(std::size_t uModel, const std::vector<SMatrix4>& vecTransforms)
{
    if (uModel >= m_vecModels.size() || m_vecModels[uModel].vertexArray.IsEmpty())
    {
        return;
    }
    SModel& model = m_vecModels[uModel];
    model.iInstanceCount = static_cast<int>(vecTransforms.size());
    if (!model.bOverlay)
    {
        model.vecTransforms = vecTransforms;
        m_bBatchBuilt = false;
    }
    if (vecTransforms.empty())
    {
        return;
    }
    model.instances.Write(AsBytes(vecTransforms), "scene instances");
    // The buffer may have a new number.
    model.vertexArray.SetBuffer(INSTANCE_BINDING, model.instances, sizeof(SMatrix4));
}

struct CSceneRenderer::SBound
{
    const SRenderState* pState = nullptr;
    const CVertexArray* pVertexArray = nullptr;
    std::optional<SVector3> color;
    std::optional<bool> bTextured;
    std::optional<bool> bBlended;
    std::optional<float> flOpacity;
    std::optional<bool> bRelief;
    // The textures on units 0 and 1.
    std::optional<std::size_t> uTexture;
    std::optional<std::size_t> uNormalTexture;
    // The clamping sampler on both units, or none.
    std::optional<bool> bClamped;
    std::optional<bool> bGround;
};

SDrawCounts CSceneRenderer::Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, ERenderStyle eStyle,
                                 bool bWireframe, const SFog& fog, bool bRelief) const
{
    SDrawCounts counts;
    SBound bound;
    SRenderState state;
    state.bDepthTest = true;
    state.bWireframe = bWireframe;
    m_program.Use();
    m_program.Set(m_iViewProjectionLocation, viewProjection);
    m_program.Set(m_iLightLocation, lightDirection);
    const bool bFlat = eStyle == ERenderStyle::FLAT;
    m_program.Set(m_iFlatLocation, bFlat);
    m_program.Set(m_iColorsOnlyLocation, eStyle == ERenderStyle::COLORS);
    bRelief = bRelief && eStyle == ERenderStyle::TEXTURED;
    m_program.Set(m_iFogColorLocation, fog.color);
    m_program.Set(m_iFogHalfLocation, fog.flHalfDistance);
    m_program.Set(m_iEyeLocation, fog.eye);
    if (!m_groundTiles.IsEmpty())
    {
        const SGroundLayout& layout = m_groundTiles.GetLayout();
        m_program.Set(m_iGroundCornerLocation, layout.corner);
        m_program.Set(m_iGroundWidthLocation, layout.flWidth);
        m_program.Set(m_iGroundIndexSizeLocation, layout.flIndexSize);
        m_program.Set(m_iGroundTileLocation, SVector2{layout.flBorder, layout.flInner});
        m_groundTiles.Bind(GROUND_TILES_UNIT, GROUND_INDEX_UNIT);
    }

    for (const SModel& model : m_vecModels)
    {
        if (model.iInstanceCount > 0)
        {
            ++counts.uMeshes;
            counts.uCopies += static_cast<std::size_t>(model.iInstanceCount);
        }
    }
    if (bFlat)
    {
        SortParts();
        // Flat, the parts with blended textures are opaque too, and the batch
        // leaves them out.
        for (const SPartRef& part : m_vecSortedParts)
        {
            counts += DrawPart(m_vecModels[part.uModel], part.uPart, state, eStyle, bRelief, false, bound);
        }
    }
    else
    {
        PrepareBatch();
        counts += DrawModel(m_batch, state, eStyle, bRelief, false, bound);
    }
    // Overlays are tested against the depth of everything else but leave it as it
    // is, so that among themselves the later triangle wins.
    SRenderState overlay = state;
    overlay.bDepthWrite = false;
    overlay.bDepthOffset = true;
    overlay.flOffsetSlope = OVERLAY_OFFSET_SLOPE;
    overlay.flOffsetSteps = OVERLAY_OFFSET_STEPS;
    for (const SModel& model : m_vecModels)
    {
        if (model.bOverlay)
        {
            counts += DrawModel(model, overlay, eStyle, bRelief, false, bound);
        }
    }
    // What shines through comes last, so that everything behind it is there. It
    // is not sorted: of several such surfaces behind each other, the one drawn
    // later covers more, wherever it is.
    SRenderState blended = state;
    blended.bDepthWrite = false;
    blended.eBlend = EBlend::ALPHA;
    SRenderState blendedOverlay = overlay;
    blendedOverlay.eBlend = EBlend::ALPHA;
    for (const SModel& model : m_vecModels)
    {
        counts += DrawModel(model, model.bOverlay ? blendedOverlay : blended, eStyle, bRelief, true, bound);
    }
    return counts;
}

void CSceneRenderer::SortParts() const
{
    if (!m_bPartsSorted)
    {
        std::ranges::sort(m_vecSortedParts, {}, [](const SPartRef& part)
                          { return std::tuple(part.uTexture, part.bClamped, part.uModel, part.uPart); });
        m_bPartsSorted = true;
    }
}

void CSceneRenderer::PrepareBatch() const
{
    SortParts();
    if (!m_bBatchBuilt)
    {
        BuildBatch();
    }
}

bool CSceneRenderer::IsBlended(const SSurface& surface) const
{
    // A color with an opacity below 1 is mixed with what lies behind, like a
    // texture with opacities.
    return surface.uTexture < m_vecTextures.size() ? m_vecBlendedTextures[surface.uTexture] : surface.flOpacity < 1.0F;
}

void CSceneRenderer::BuildBatch() const
{
    const CStopwatch time;
    struct SGroup
    {
        SSurface surface;
        bool bClamped;
        std::vector<SMeshVertex> vecVertices;
    };
    std::vector<SGroup> vecGroups;
    std::map<std::tuple<std::size_t, bool, bool, float, float, float>, std::size_t> groupOf;
    std::size_t uParts = 0;
    for (const SPartRef& ref : m_vecSortedParts)
    {
        const SModel& model = m_vecModels[ref.uModel];
        if (model.iInstanceCount == 0)
        {
            continue;
        }
        const SSurface& surface = model.vecSurfaces[ref.uPart];
        if (IsBlended(surface))
        {
            continue;
        }
        const bool bTextured = surface.uTexture < m_vecTextures.size();
        // With a texture only the texture matters, without one only the color.
        const SVector3 color = bTextured ? SVector3{} : surface.color;
        const auto key = std::tuple(bTextured ? surface.uTexture : NO_TEXTURE, ref.bClamped, surface.bGround, color.flX,
                                    color.flY, color.flZ);
        const auto [it, bNew] = groupOf.try_emplace(key, vecGroups.size());
        if (bNew)
        {
            vecGroups.push_back({.surface = surface, .bClamped = ref.bClamped, .vecVertices = {}});
        }
        std::vector<SMeshVertex>& vecTarget = vecGroups[it->second].vecVertices;
        const SMeshPart& part = model.vecParts[ref.uPart];
        for (const SMatrix4& transform : model.vecTransforms)
        {
            for (std::size_t i = part.uFirstVertex; i < part.uFirstVertex + part.uVertexCount; ++i)
            {
                const SMeshVertex& vertex = model.vecVertices[i];
                vecTarget.push_back({.position = TransformPoint(transform, vertex.position),
                                     .normal = TransformDirection(transform, vertex.normal),
                                     .textureCoordinate = vertex.textureCoordinate});
            }
        }
        ++uParts;
    }

    m_batch = SModel{};
    std::vector<SMeshVertex> vecVertices;
    for (SGroup& group : vecGroups)
    {
        m_batch.vecParts.push_back(
            {.uMaterialSlot = 0, .uFirstVertex = vecVertices.size(), .uVertexCount = group.vecVertices.size()});
        m_batch.vecSurfaces.push_back(group.surface);
        m_batch.vecClamped.push_back(group.bClamped);
        vecVertices.insert(vecVertices.end(), group.vecVertices.begin(), group.vecVertices.end());
    }
    m_bBatchBuilt = true;
    if (!vecVertices.empty())
    {
        CreateVertexArray(m_batch, vecVertices);
        m_batch.instances.Write(AsBytes(std::vector<SMatrix4>{IDENTITY}), "scene batch");
        m_batch.vertexArray.SetBuffer(INSTANCE_BINDING, m_batch.instances, sizeof(SMatrix4));
        m_batch.iInstanceCount = 1;
    }
    LogDebug("Scene: batch of {} parts drawn as {}, {} vertices, built in {:.1f} ms", uParts, vecGroups.size(),
             vecVertices.size(), time.GetMilliseconds());
}

SDrawCounts CSceneRenderer::DrawModel(const SModel& model, const SRenderState& state, ERenderStyle eStyle, bool bRelief,
                                      bool bBlended, SBound& bound) const
{
    SDrawCounts counts;
    if (model.iInstanceCount == 0)
    {
        return counts;
    }
    for (std::size_t i = 0; i < model.vecParts.size(); ++i)
    {
        counts += DrawPart(model, i, state, eStyle, bRelief, bBlended, bound);
    }
    return counts;
}

SDrawCounts CSceneRenderer::DrawPart(const SModel& model, std::size_t uPart, const SRenderState& state,
                                     ERenderStyle eStyle, bool bRelief, bool bBlended, SBound& bound) const
{
    SDrawCounts counts;
    if (model.iInstanceCount == 0)
    {
        return counts;
    }
    const SSurface& surface = model.vecSurfaces[uPart];
    const bool bFlat = eStyle == ERenderStyle::FLAT;
    const bool bTextured = !bFlat && surface.uTexture < m_vecTextures.size();
    if ((bFlat ? surface.flOpacity < 1.0F : IsBlended(surface)) != bBlended)
    {
        return counts;
    }
    if (bound.pState != &state)
    {
        ApplyRenderState(state);
        bound.pState = &state;
    }
    if (bound.pVertexArray != &model.vertexArray)
    {
        model.vertexArray.Bind();
        bound.pVertexArray = &model.vertexArray;
    }
    // The color of the texture counts only in the style with colors only.
    const SVector3& color = bTextured ? m_vecTextureColors[surface.uTexture] : surface.color;
    SetChanged(m_program, m_iColorLocation, bFlat ? AMBER : color, bound.color);
    SetChanged(m_program, m_iTexturedLocation, bTextured, bound.bTextured);
    SetChanged(m_program, m_iBlendedLocation, bBlended, bound.bBlended);
    SetChanged(m_program, m_iOpacityLocation, bTextured ? 1.0F : surface.flOpacity, bound.flOpacity);
    SetChanged(m_program, m_iGroundLocation, !bFlat && surface.bGround && !m_groundTiles.IsEmpty(), bound.bGround);
    if (bTextured && bound.uTexture != surface.uTexture)
    {
        m_vecTextures[surface.uTexture].Bind(0);
        bound.uTexture = surface.uTexture;
    }
    const bool bClamped = model.vecClamped[uPart];
    if (bound.bClamped != bClamped)
    {
        if (bClamped)
        {
            m_clampSampler.Bind(0);
            m_clampSampler.Bind(1);
        }
        else
        {
            CSampler::Release(0);
            CSampler::Release(1);
        }
        bound.bClamped = bClamped;
    }
    const bool bShowRelief = bRelief && bTextured && !m_vecNormalTextures[surface.uTexture].IsEmpty();
    SetChanged(m_program, m_iReliefLocation, bShowRelief, bound.bRelief);
    if (bShowRelief && bound.uNormalTexture != surface.uTexture)
    {
        m_vecNormalTextures[surface.uTexture].Bind(1);
        bound.uNormalTexture = surface.uTexture;
    }
    gl::DrawArraysInstanced(GL_TRIANGLES, static_cast<GLint>(model.vecParts[uPart].uFirstVertex),
                            static_cast<GLsizei>(model.vecParts[uPart].uVertexCount), model.iInstanceCount);
    counts.uDrawCalls = 1;
    counts.uTriangles = model.vecParts[uPart].uVertexCount / 3 * static_cast<std::size_t>(model.iInstanceCount);
    return counts;
}

SDrawCounts CSceneRenderer::DrawSky(const SSkyView& sky) const
{
    // Without a depth test nothing is written to the depth buffer either.
    ApplyRenderState({});
    // The sky repeats its texture.
    CSampler::Release(0);
    m_skyProgram.Use();
    m_skyProgram.Set(m_skyLocations.iForward, sky.forward);
    m_skyProgram.Set(m_skyLocations.iRight, sky.right);
    m_skyProgram.Set(m_skyLocations.iUp, sky.up);
    m_skyProgram.Set(m_skyLocations.iHorizonColor, sky.horizonColor);
    m_skyProgram.Set(m_skyLocations.iHeight, sky.flHeight);
    m_skyProgram.Set(m_skyLocations.iRepeat, sky.flRepeat);
    m_skyProgram.Set(m_skyLocations.iOffset, sky.offset);
    m_skyProgram.Set(m_skyLocations.iHaze, SVector2{sky.flHazeFull, sky.flHazeEnd});
    const bool bTextured = sky.uTexture < m_vecTextures.size();
    m_skyProgram.Set(m_skyLocations.iTextured, bTextured);
    if (bTextured)
    {
        m_vecTextures[sky.uTexture].Bind(0);
    }
    m_skyVertexArray.Bind();
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
    return {.uDrawCalls = 1};
}

std::size_t CSceneRenderer::AddLineSet()
{
    SLineSet& set = m_vecLineSets.emplace_back();
    // Without the program there is no context either; the set stays empty.
    if (IsCreated())
    {
        set.vertexArray.Create("scene lines");
        set.vertexArray.AddAttribute(0, 3, 0, VERTEX_BINDING);
    }
    return m_vecLineSets.size() - 1;
}

void CSceneRenderer::SetLines(std::size_t uSet, const std::vector<SVector3>& vecPoints)
{
    if (uSet >= m_vecLineSets.size() || m_vecLineSets[uSet].vertexArray.IsEmpty())
    {
        return;
    }
    SLineSet& set = m_vecLineSets[uSet];
    set.iPointCount = static_cast<int>(vecPoints.size());
    if (vecPoints.empty())
    {
        set.points.Reset();
        return;
    }
    set.points.Write(AsBytes(vecPoints), "scene lines");
    // The buffer may have a new number.
    set.vertexArray.SetBuffer(VERTEX_BINDING, set.points, sizeof(SVector3));
}

SDrawCounts CSceneRenderer::DrawEdges(const SMatrix4& viewProjection, const SVector3& color) const
{
    SDrawCounts counts;
    PrepareBatch();
    SRenderState state;
    state.bDepthTest = true;
    state.bDepthWrite = false;
    state.bWireframe = true;
    state.bDepthOffset = true;
    state.flOffsetSlope = OVERLAY_OFFSET_SLOPE;
    state.flOffsetSteps = OVERLAY_OFFSET_STEPS;
    ApplyRenderState(state);
    m_edgeProgram.Use();
    m_edgeProgram.Set(m_iEdgeViewProjectionLocation, viewProjection);
    m_edgeProgram.Set(m_iEdgeColorLocation, color);
    // The batch holds the opaque parts of all copies, the models have the rest.
    const auto DrawParts = [&](const SModel& model, bool bBlended)
    {
        if (model.iInstanceCount == 0)
        {
            return;
        }
        bool bBound = false;
        for (std::size_t i = 0; i < model.vecParts.size(); ++i)
        {
            const SSurface& surface = model.vecSurfaces[i];
            if (surface.bGround || IsBlended(surface) != bBlended)
            {
                continue;
            }
            if (!bBound)
            {
                model.vertexArray.Bind();
                bBound = true;
            }
            gl::DrawArraysInstanced(GL_TRIANGLES, static_cast<GLint>(model.vecParts[i].uFirstVertex),
                                    static_cast<GLsizei>(model.vecParts[i].uVertexCount), model.iInstanceCount);
            ++counts.uDrawCalls;
        }
    };
    DrawParts(m_batch, false);
    for (const SModel& model : m_vecModels)
    {
        if (!model.bOverlay)
        {
            DrawParts(model, true);
        }
    }
    return counts;
}

SDrawCounts CSceneRenderer::DrawLines(std::size_t uSet, const SMatrix4& viewProjection, const SVector3& color) const
{
    if (uSet >= m_vecLineSets.size() || m_vecLineSets[uSet].iPointCount == 0)
    {
        return {};
    }
    const SLineSet& set = m_vecLineSets[uSet];
    SRenderState state;
    state.bDepthTest = true;
    ApplyRenderState(state);
    m_lineProgram.Use();
    m_lineProgram.Set(m_iLineViewProjectionLocation, viewProjection);
    m_lineProgram.Set(m_iLineColorLocation, color);
    set.vertexArray.Bind();
    gl::DrawArrays(GL_LINES, 0, set.iPointCount);
    return {.uDrawCalls = 1};
}

} // namespace amber
