/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_tiles.hpp
 * Purpose: The ground textures of the terrain: the flat terrain objects drawn
 *          from above into square tiles, which the scene shader lays onto the
 *          terrain surface. Near the eye the tiles are small and sharp, far
 *          away large and coarse; they are drawn when they are needed.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"
#include "render/buffer.hpp"
#include "render/gl_name.hpp"
#include "render/shader_program.hpp"
#include "render/surface.hpp"
#include "render/texture.hpp"
#include "render/vertex_array.hpp"
#include "world/mesh_data.hpp"
#include "world/terrain_object.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace amber
{

// The square of the terrain is divided like a quadtree: level l has 2^l x 2^l
// tiles. Each tile is a picture of TILE_PIXELS x TILE_PIXELS, of which a border
// of TILE_BORDER pixels shows what lies around the tile, so that its smaller
// mipmap levels blend with the neighbors.
constexpr int TILE_PIXELS = 512;
constexpr int TILE_BORDER = 4;
// The level of the smallest tiles, 8 units wide on the 2048 units of the
// levels of the game, which shows their textures at full size. The index has
// one entry per tile of it.
constexpr std::uint32_t FINEST_TILE_LEVEL = 8;

// Where the tiles lie, for the scene shader.
struct SGroundLayout
{
    // Lower left corner of the square of the terrain in world coordinates.
    SVector2 corner;
    float flWidth = 0.0F;
    // Entries of the index along one side.
    float flIndexSize = 0.0F;
    // The border and the inner part of a tile as shares of its width.
    float flBorder = 0.0F;
    float flInner = 0.0F;
};

// The textures the surfaces of the objects name, for the time of a call.
struct STileTextures
{
    std::span<const CTexture> textures;
    // One per texture: it is mixed with what lies below.
    const std::vector<bool>& vecBlended;
    // One per texture: what it shows with colors only.
    std::span<const SVector3> colors;
    // Reads a texture without repeating it.
    const CSampler& clampSampler;
};

// Needs the OpenGL context from Create until destruction.
class CTerrainTiles
{
public:
    // Compiles the shader that draws the tiles. Returns false and logs the
    // reason.
    bool Create();

    // Removes the objects and the tiles; the shader stays.
    void Clear();

    // True while there are no tiles.
    bool IsEmpty() const
    {
        return m_tiles.IsEmpty();
    }

    // Takes the flat terrain objects and draws the large tiles, which stay. mesh
    // holds all objects in world coordinates, vecSurfaces has one entry per
    // part, objects lists their parts in the order of drawing. The tiles cover
    // the square with the lower left corner and the width.
    void Build(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces, std::span<const STerrainObject> objects,
               const SVector2& corner, float flWidth, const STileTextures& textures);

    // Whether the tiles show the colors of the textures instead of the textures.
    // After a change the large tiles are drawn again and the others are missing
    // until Update draws them. Returns true if that was a change.
    bool SetColorsOnly(bool bColorsOnly, const STileTextures& textures);

    // Chooses the tiles for an eye flAboveGround over the ground, draws a few
    // of those still missing, the nearest first, or with bAll all of them, and
    // points the index to the best ones there are.
    // Returns the tiles drawn.
    std::size_t Update(const SVector3& eye, float flAboveGround, bool bAll, const STileTextures& textures);

    // Makes the tiles readable at uTilesUnit and their index at uIndexUnit.
    void Bind(std::uint32_t uTilesUnit, std::uint32_t uIndexUnit) const;

    const SGroundLayout& GetLayout() const
    {
        return m_layout;
    }

private:
    // How much a tile matters for the eye: its width divided by its distance.
    float Weight(std::uint32_t uKey, const SVector3& eye, float flAboveGround) const;
    // The tiles that fit the eye best within the layers there are, each with
    // its weight, by splitting those that matter most first.
    std::vector<std::pair<float, std::uint32_t>> ChooseTiles(const SVector3& eye, float flAboveGround) const;
    // A layer to draw into: a free one, or that of the tile which is not wanted
    // and matters least. -1 if there is none.
    int TakeLayer(const SVector3& eye, float flAboveGround);
    // Draws the tiles (key, layer) and makes them present.
    void DrawTiles(const std::vector<std::pair<std::uint32_t, int>>& vecTiles, const STileTextures& textures);
    // Draws the objects that reach into the tile uKey into the layer iLayer;
    // the framebuffer and the program are set up.
    void DrawTile(std::uint32_t uKey, int iLayer, const STileTextures& textures);
    // Points every entry of the index to the present tile closest in level to
    // the wanted one there, preferring larger ones, and hands it over.
    void UpdateIndex();

    CShaderProgram m_program;
    int m_iCornerLocation = -1;
    int m_iWidthLocation = -1;
    int m_iColorLocation = -1;
    int m_iTexturedLocation = -1;
    int m_iBlendedLocation = -1;
    int m_iColorsOnlyLocation = -1;
    bool m_bColorsOnly = false;

    // The objects, as Build got them.
    CBuffer m_vertices;
    CVertexArray m_vertexArray;
    std::vector<SMeshPart> m_vecParts;
    std::vector<SSurface> m_vecSurfaces;
    // Per part: its texture is shown at most once and must not repeat.
    std::vector<bool> m_vecClamped;
    std::vector<STerrainObject> m_vecObjects;

    CGlName<&DeleteGlFramebuffer> m_framebuffer;
    // One layer per tile, and a view of each to compute its mipmap levels.
    CTexture m_tiles;
    std::vector<CTexture> m_vecLayerViews;
    // The tiles drawn, by key, with their layer.
    std::unordered_map<std::uint32_t, int> m_present;
    std::vector<int> m_vecFreeLayers;
    // Keys of the tiles chosen last, sorted.
    std::vector<std::uint32_t> m_vecWanted;
    // Per tile of the finest level: 1 + the layer that shows it, 0 for none,
    // and the level of that tile.
    std::vector<std::uint16_t> m_vecIndex;
    CTexture m_index;
    SGroundLayout m_layout;
};

} // namespace amber
