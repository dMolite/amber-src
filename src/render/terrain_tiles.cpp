/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_tiles.cpp
 * Purpose: Draws the flat terrain objects from above into the tiles of the
 *          ground, see terrain_tiles.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/terrain_tiles.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "render/gl/gl_loader.hpp"
#include "render/render_state.hpp"
#include "shader_sources.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <queue>

namespace amber
{

namespace
{

// Layers of the tiles: 512 x 512 pixels each, about 430 MB with their mipmap
// levels.
constexpr int TILE_LAYERS = 320;
// Tiles of this level and larger ones, 21 in all, are drawn once and stay, so
// that every place of the ground always has a tile.
constexpr std::uint32_t KEPT_TILE_LEVEL = 2;
// A tile is split into four once it is wider than this share of its distance.
// Then one pixel of it covers about one pixel of the screen.
constexpr float SPLIT_WEIGHT = 0.5F;
// Tiles drawn per update, so that a frame waits little for them.
constexpr std::size_t TILES_PER_UPDATE = 6;
// Lower eyes count as this high, so that the tiles under them stay few.
constexpr float LOWEST_EYE = 1.0F;

constexpr std::uint32_t VERTEX_BINDING = 0;

// A tile as one number: its level, then its row and column of that level.
constexpr std::uint32_t TileKey(std::uint32_t uLevel, std::uint32_t uX, std::uint32_t uY)
{
    return (uLevel << 16U) | (uY << 8U) | uX;
}

constexpr std::uint32_t TileLevel(std::uint32_t uKey)
{
    return uKey >> 16U;
}

constexpr std::uint32_t TileX(std::uint32_t uKey)
{
    return uKey & 0xFFU;
}

constexpr std::uint32_t TileY(std::uint32_t uKey)
{
    return (uKey >> 8U) & 0xFFU;
}

// The tiles that always stay.
std::vector<std::uint32_t> KeptTiles()
{
    std::vector<std::uint32_t> vecKeys;
    for (std::uint32_t uLevel = 0; uLevel <= KEPT_TILE_LEVEL; ++uLevel)
    {
        for (std::uint32_t uY = 0; uY < 1U << uLevel; ++uY)
        {
            for (std::uint32_t uX = 0; uX < 1U << uLevel; ++uX)
            {
                vecKeys.push_back(TileKey(uLevel, uX, uY));
            }
        }
    }
    return vecKeys;
}

// Whatever drew before gets its target, viewport and state back.
class CTileTarget
{
public:
    explicit CTileTarget(std::uint32_t uFramebuffer)
    {
        gl::GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &m_iPrevious);
        gl::GetIntegerv(GL_VIEWPORT, m_viewport.data());
        gl::BindFramebuffer(GL_FRAMEBUFFER, uFramebuffer);
        gl::Viewport(0, 0, TILE_PIXELS, TILE_PIXELS);
        ApplyRenderState({.eBlend = EBlend::LAYERS});
    }

    ~CTileTarget()
    {
        CSampler::Release(0);
        // Releasing the vertex array while the program is in use makes the
        // driver build the shader again for the empty state, so the program
        // goes first.
        CShaderProgram::Release();
        CVertexArray::Release();
        gl::BindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(m_iPrevious));
        gl::Viewport(m_viewport[0], m_viewport[1], m_viewport[2], m_viewport[3]);
    }

    CTileTarget(const CTileTarget&) = delete;
    CTileTarget& operator=(const CTileTarget&) = delete;
    CTileTarget(CTileTarget&&) = delete;
    CTileTarget& operator=(CTileTarget&&) = delete;

private:
    GLint m_iPrevious = 0;
    std::array<GLint, 4> m_viewport{};
};

} // namespace

bool CTerrainTiles::Create()
{
    if (!m_program.Create("terrain tiles", shaders::TERRAIN_TILES_VERT, shaders::TERRAIN_TILES_FRAG))
    {
        return false;
    }
    m_iCornerLocation = m_program.GetLocation("uCorner");
    m_iWidthLocation = m_program.GetLocation("uWidth");
    m_iColorLocation = m_program.GetLocation("uColor");
    m_iTexturedLocation = m_program.GetLocation("uTextured");
    m_iBlendedLocation = m_program.GetLocation("uBlended");
    m_iColorsOnlyLocation = m_program.GetLocation("uColorsOnly");
    return true;
}

void CTerrainTiles::Clear()
{
    m_vertexArray.Reset();
    m_vertices.Reset();
    m_vecParts.clear();
    m_vecSurfaces.clear();
    m_vecClamped.clear();
    m_vecObjects.clear();
    m_framebuffer.Reset();
    // The views first, then the texture they show.
    m_vecLayerViews.clear();
    m_tiles.Reset();
    m_present.clear();
    m_vecFreeLayers.clear();
    m_vecWanted.clear();
    m_vecIndex.clear();
    m_index.Reset();
    m_layout = {};
    m_bColorsOnly = false;
}

void CTerrainTiles::Build(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces,
                          std::span<const STerrainObject> objects, const SVector2& corner, float flWidth,
                          const STileTextures& textures)
{
    Clear();
    if (m_program.IsEmpty() || mesh.vecVertices.empty() || vecSurfaces.size() != mesh.vecParts.size() ||
        flWidth <= 0.0F)
    {
        return;
    }
    const CStopwatch time;
    m_vecParts = mesh.vecParts;
    m_vecSurfaces = vecSurfaces;
    for (const SMeshPart& part : mesh.vecParts)
    {
        m_vecClamped.push_back(StaysInsideTexture(mesh, part));
    }
    m_vecObjects.assign(objects.begin(), objects.end());
    m_vertices.Create(std::as_bytes(std::span(mesh.vecVertices)), "terrain tile vertices");
    m_vertexArray.Create("terrain tiles");
    m_vertexArray.SetBuffer(VERTEX_BINDING, m_vertices, sizeof(SMeshVertex));
    m_vertexArray.AddAttribute(0, 3, offsetof(SMeshVertex, position), VERTEX_BINDING);
    m_vertexArray.AddAttribute(2, 2, offsetof(SMeshVertex, textureCoordinate), VERTEX_BINDING);

    m_tiles.CreateLayers(TILE_PIXELS, TILE_LAYERS, "terrain tiles");
    m_vecLayerViews.resize(TILE_LAYERS);
    for (int iLayer = 0; iLayer < TILE_LAYERS; ++iLayer)
    {
        m_vecLayerViews[static_cast<std::size_t>(iLayer)].CreateLayerView(m_tiles, iLayer, "terrain tile");
    }
    // Taken from the back, so the first layers are used first.
    for (int iLayer = TILE_LAYERS - 1; iLayer >= 0; --iLayer)
    {
        m_vecFreeLayers.push_back(iLayer);
    }
    GLuint uFramebuffer = 0;
    gl::CreateFramebuffers(1, &uFramebuffer);
    gl::Label(GL_FRAMEBUFFER, uFramebuffer, "terrain tiles");
    m_framebuffer = CGlName<&DeleteGlFramebuffer>(uFramebuffer);
    m_layout.corner = corner;
    m_layout.flWidth = flWidth;
    m_layout.flIndexSize = static_cast<float>(1U << FINEST_TILE_LEVEL);
    m_layout.flBorder = static_cast<float>(TILE_BORDER) / static_cast<float>(TILE_PIXELS);
    m_layout.flInner = 1.0F - 2.0F * m_layout.flBorder;

    std::vector<std::pair<std::uint32_t, int>> vecKept;
    for (const std::uint32_t uKey : KeptTiles())
    {
        vecKept.emplace_back(uKey, m_vecFreeLayers.back());
        m_vecFreeLayers.pop_back();
    }
    DrawTiles(vecKept, textures);
    const std::uint32_t uIndexSide = 1U << FINEST_TILE_LEVEL;
    m_vecIndex.assign(std::size_t{uIndexSide} * uIndexSide * 2, 0);
    UpdateIndex();
    LogInfo("Terrain tiles: {} layers of {} x {} pixels for {} flat objects, {} drawn in {:.0f} ms", TILE_LAYERS,
            TILE_PIXELS, TILE_PIXELS, m_vecObjects.size(), vecKept.size(), time.GetMilliseconds());
}

bool CTerrainTiles::SetColorsOnly(bool bColorsOnly, const STileTextures& textures)
{
    if (IsEmpty() || bColorsOnly == m_bColorsOnly)
    {
        return false;
    }
    m_bColorsOnly = bColorsOnly;
    std::vector<std::pair<std::uint32_t, int>> vecKept;
    for (const auto& [uKey, iLayer] : m_present)
    {
        if (TileLevel(uKey) <= KEPT_TILE_LEVEL)
        {
            vecKept.emplace_back(uKey, iLayer);
        }
        else
        {
            m_vecFreeLayers.push_back(iLayer);
        }
    }
    m_present.clear();
    DrawTiles(vecKept, textures);
    UpdateIndex();
    return true;
}

std::size_t CTerrainTiles::Update(const SVector3& eye, float flAboveGround, bool bAll, const STileTextures& textures)
{
    if (IsEmpty())
    {
        return 0;
    }
    const CStopwatch time;
    std::vector<std::pair<float, std::uint32_t>> vecChosen = ChooseTiles(eye, flAboveGround);
    std::vector<std::uint32_t> vecWanted;
    vecWanted.reserve(vecChosen.size());
    for (const auto& chosen : vecChosen)
    {
        vecWanted.push_back(chosen.second);
    }
    std::ranges::sort(vecWanted);
    bool bChanged = vecWanted != m_vecWanted;
    m_vecWanted = std::move(vecWanted);

    // The missing ones that matter most first.
    std::erase_if(vecChosen, [this](const auto& chosen) { return m_present.contains(chosen.second); });
    std::ranges::sort(vecChosen, std::ranges::greater{});
    std::vector<std::pair<std::uint32_t, int>> vecDrawn;
    for (const auto& chosen : vecChosen)
    {
        if (!bAll && vecDrawn.size() == TILES_PER_UPDATE)
        {
            break;
        }
        const int iLayer = TakeLayer(eye, flAboveGround);
        if (iLayer < 0)
        {
            break;
        }
        vecDrawn.emplace_back(chosen.second, iLayer);
    }
    if (!vecDrawn.empty())
    {
        DrawTiles(vecDrawn, textures);
        bChanged = true;
    }
    if (bChanged)
    {
        UpdateIndex();
    }
    if (bAll)
    {
        LogDebug("Terrain tiles: {} of {} drawn at once in {:.0f} ms", vecDrawn.size(), m_vecWanted.size(),
                 time.GetMilliseconds());
    }
    return vecDrawn.size();
}

float CTerrainTiles::Weight(std::uint32_t uKey, const SVector3& eye, float flAboveGround) const
{
    const float flTile = m_layout.flWidth / static_cast<float>(1U << TileLevel(uKey));
    const float flLowX = m_layout.corner.flX + static_cast<float>(TileX(uKey)) * flTile;
    const float flLowY = m_layout.corner.flY + static_cast<float>(TileY(uKey)) * flTile;
    const float flDX = std::max({flLowX - eye.flX, 0.0F, eye.flX - flLowX - flTile});
    const float flDY = std::max({flLowY - eye.flY, 0.0F, eye.flY - flLowY - flTile});
    const float flHeight = std::max(flAboveGround, LOWEST_EYE);
    return flTile / std::sqrt(flDX * flDX + flDY * flDY + flHeight * flHeight);
}

std::vector<std::pair<float, std::uint32_t>> CTerrainTiles::ChooseTiles(const SVector3& eye, float flAboveGround) const
{
    // The kept tiles need no layer of their own.
    const std::size_t uLayers = static_cast<std::size_t>(TILE_LAYERS) - KeptTiles().size();
    std::priority_queue<std::pair<float, std::uint32_t>> open;
    open.emplace(Weight(TileKey(0, 0, 0), eye, flAboveGround), TileKey(0, 0, 0));
    // Tiles in open or chosen that need a layer.
    std::size_t uUsed = 0;
    std::vector<std::pair<float, std::uint32_t>> vecChosen;
    while (!open.empty())
    {
        const auto [flWeight, uKey] = open.top();
        open.pop();
        const std::uint32_t uLevel = TileLevel(uKey);
        const std::size_t uAfter = uUsed - (uLevel > KEPT_TILE_LEVEL ? 1 : 0) + (uLevel + 1 > KEPT_TILE_LEVEL ? 4 : 0);
        if (uLevel < FINEST_TILE_LEVEL && flWeight > SPLIT_WEIGHT && uAfter <= uLayers)
        {
            uUsed = uAfter;
            for (std::uint32_t uChild = 0; uChild < 4; ++uChild)
            {
                const std::uint32_t uChildKey =
                    TileKey(uLevel + 1, TileX(uKey) * 2 + (uChild & 1U), TileY(uKey) * 2 + (uChild >> 1U));
                open.emplace(Weight(uChildKey, eye, flAboveGround), uChildKey);
            }
        }
        else
        {
            vecChosen.emplace_back(flWeight, uKey);
        }
    }
    return vecChosen;
}

int CTerrainTiles::TakeLayer(const SVector3& eye, float flAboveGround)
{
    if (!m_vecFreeLayers.empty())
    {
        const int iLayer = m_vecFreeLayers.back();
        m_vecFreeLayers.pop_back();
        return iLayer;
    }
    auto itLeast = m_present.end();
    float flLeast = std::numeric_limits<float>::max();
    for (auto it = m_present.begin(); it != m_present.end(); ++it)
    {
        if (TileLevel(it->first) <= KEPT_TILE_LEVEL || std::ranges::binary_search(m_vecWanted, it->first))
        {
            continue;
        }
        const float flWeight = Weight(it->first, eye, flAboveGround);
        if (flWeight < flLeast)
        {
            flLeast = flWeight;
            itLeast = it;
        }
    }
    if (itLeast == m_present.end())
    {
        return -1;
    }
    const int iLayer = itLeast->second;
    m_present.erase(itLeast);
    return iLayer;
}

void CTerrainTiles::DrawTiles(const std::vector<std::pair<std::uint32_t, int>>& vecTiles, const STileTextures& textures)
{
    {
        const CTileTarget target(m_framebuffer.Get());
        m_program.Use();
        m_program.Set(m_iColorsOnlyLocation, m_bColorsOnly);
        m_vertexArray.Bind();
        for (const auto& [uKey, iLayer] : vecTiles)
        {
            DrawTile(uKey, iLayer, textures);
        }
    }
    for (const auto& [uKey, iLayer] : vecTiles)
    {
        m_vecLayerViews[static_cast<std::size_t>(iLayer)].UpdateMipmaps();
        m_present[uKey] = iLayer;
    }
}

void CTerrainTiles::DrawTile(std::uint32_t uKey, int iLayer, const STileTextures& textures)
{
    const GLuint uFramebuffer = m_framebuffer.Get();
    gl::NamedFramebufferTextureLayer(uFramebuffer, GL_COLOR_ATTACHMENT0, m_tiles.GetId(), 0, iLayer);
    constexpr std::array<GLfloat, 4> NOTHING = {0.0F, 0.0F, 0.0F, 0.0F};
    gl::ClearNamedFramebufferfv(uFramebuffer, GL_COLOR, 0, NOTHING.data());

    // The picture reaches over the tile by its border.
    const float flTile = m_layout.flWidth / static_cast<float>(1U << TileLevel(uKey));
    const float flPixel = flTile / static_cast<float>(TILE_PIXELS - 2 * TILE_BORDER);
    const float flBorder = static_cast<float>(TILE_BORDER) * flPixel;
    const SVector2 low = {m_layout.corner.flX + static_cast<float>(TileX(uKey)) * flTile - flBorder,
                          m_layout.corner.flY + static_cast<float>(TileY(uKey)) * flTile - flBorder};
    const float flWidth = flTile + 2.0F * flBorder;
    m_program.Set(m_iCornerLocation, low);
    m_program.Set(m_iWidthLocation, flWidth);

    std::optional<bool> bClampedBound;
    for (const STerrainObject& object : m_vecObjects)
    {
        if (object.box.maximum.flX < low.flX || object.box.minimum.flX > low.flX + flWidth ||
            object.box.maximum.flY < low.flY || object.box.minimum.flY > low.flY + flWidth)
        {
            continue;
        }
        for (std::size_t uPart = object.uFirstPart; uPart < object.uFirstPart + object.uPartCount; ++uPart)
        {
            const SMeshPart& part = m_vecParts[uPart];
            const SSurface& surface = m_vecSurfaces[uPart];
            const bool bTextured = surface.uTexture < textures.textures.size();
            m_program.Set(m_iTexturedLocation, bTextured);
            m_program.Set(m_iColorLocation, bTextured ? textures.colors[surface.uTexture] : surface.color);
            m_program.Set(m_iBlendedLocation, bTextured && textures.vecBlended[surface.uTexture]);
            if (bTextured)
            {
                textures.textures[surface.uTexture].Bind(0);
                if (bClampedBound != m_vecClamped[uPart])
                {
                    if (m_vecClamped[uPart])
                    {
                        textures.clampSampler.Bind(0);
                    }
                    else
                    {
                        CSampler::Release(0);
                    }
                    bClampedBound = m_vecClamped[uPart];
                }
            }
            gl::DrawArrays(GL_TRIANGLES, static_cast<GLint>(part.uFirstVertex),
                           static_cast<GLsizei>(part.uVertexCount));
        }
    }
}

void CTerrainTiles::UpdateIndex()
{
    const std::uint32_t uSide = 1U << FINEST_TILE_LEVEL;
    const auto ForCells = [uSide](std::uint32_t uKey, const auto& Do)
    {
        const std::uint32_t uCells = 1U << (FINEST_TILE_LEVEL - TileLevel(uKey));
        for (std::uint32_t uY = TileY(uKey) * uCells; uY < (TileY(uKey) + 1) * uCells; ++uY)
        {
            for (std::uint32_t uX = TileX(uKey) * uCells; uX < (TileX(uKey) + 1) * uCells; ++uX)
            {
                Do(std::size_t{uY} * uSide + uX);
            }
        }
    };
    std::vector<std::uint8_t> vecWantedLevel(std::size_t{uSide} * uSide, 0);
    for (const std::uint32_t uKey : m_vecWanted)
    {
        ForCells(uKey, [&](std::size_t uCell) { vecWantedLevel[uCell] = static_cast<std::uint8_t>(TileLevel(uKey)); });
    }
    // Lower is better: the wanted level, then ever larger tiles, then smaller
    // ones.
    std::vector<std::uint32_t> vecRank(vecWantedLevel.size(), std::numeric_limits<std::uint32_t>::max());
    for (const auto& [uKey, iLayer] : m_present)
    {
        const std::uint32_t uLevel = TileLevel(uKey);
        ForCells(uKey,
                 [&, uLevel, iLayer](std::size_t uCell)
                 {
                     const std::uint32_t uWanted = vecWantedLevel[uCell];
                     const std::uint32_t uRank =
                         uLevel <= uWanted ? uWanted - uLevel : FINEST_TILE_LEVEL + uLevel - uWanted;
                     if (uRank < vecRank[uCell])
                     {
                         vecRank[uCell] = uRank;
                         m_vecIndex[uCell * 2] = static_cast<std::uint16_t>(iLayer + 1);
                         m_vecIndex[uCell * 2 + 1] = static_cast<std::uint16_t>(uLevel);
                     }
                 });
    }
    if (m_index.IsEmpty())
    {
        m_index.CreateNumberPairs(uSide, uSide, m_vecIndex, "terrain tile index");
    }
    else
    {
        m_index.UpdateNumberPairs(m_vecIndex);
    }
}

void CTerrainTiles::Bind(std::uint32_t uTilesUnit, std::uint32_t uIndexUnit) const
{
    m_tiles.Bind(uTilesUnit);
    m_index.Bind(uIndexUnit);
}

} // namespace amber
