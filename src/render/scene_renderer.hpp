/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_renderer.hpp
 * Purpose: Draws any number of copies of meshes, flat shaded or textured, with
 *          simple lighting. Owns the shader, the vertex buffers and textures.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/texture.hpp"
#include "math/matrix.hpp"
#include "render/buffer.hpp"
#include "render/shader_program.hpp"
#include "render/surface.hpp"
#include "render/terrain_tiles.hpp"
#include "render/texture.hpp"
#include "render/vertex_array.hpp"
#include "world/mesh_data.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace amber
{

struct SRenderState;

// Things fade into the fog color with their distance from the eye.
struct SFog
{
    SVector3 color = {0.0F, 0.0F, 0.0F};
    // Distance at which half of the color is fog. 0 turns the fog off.
    float flHalfDistance = 0.0F;
    SVector3 eye = {0.0F, 0.0F, 0.0F};
};

// A flat layer of clouds high above the eye.
struct SSkyView
{
    // Number returned by AddTexture, or NO_TEXTURE for a sky of one color.
    std::size_t uTexture = NO_TEXTURE;
    // Direction of the camera, and the directions to the right and upper edge of
    // the picture seen from there.
    SVector3 forward;
    SVector3 right;
    SVector3 up;
    // Color below the horizon and of the haze above it.
    SVector3 horizonColor;
    // Height of the layer above the eye.
    float flHeight;
    // Distance after which the texture repeats.
    float flRepeat;
    // Moves the texture, in the same unit.
    SVector2 offset;
    // Height of the view direction (0 horizon, 1 straight up) up to which the
    // haze covers the sky completely, and from which on there is none.
    float flHazeFull;
    float flHazeEnd;
};

enum class ERenderStyle
{
    // One color, every triangle evenly lit.
    FLAT,
    // Textures and colors of the materials, smoothly lit.
    TEXTURED,
    // The same, but each texture shows only its one color; what is transparent
    // in it stays so.
    COLORS,
};

// What was drawn, for the debug overlay. Lines, edges and the sky count as draw
// calls only.
struct SDrawCounts
{
    std::size_t uDrawCalls = 0;
    // The meshes with at least one copy, and their copies.
    std::size_t uMeshes = 0;
    std::size_t uCopies = 0;
    std::size_t uTriangles = 0;

    SDrawCounts& operator+=(const SDrawCounts& other)
    {
        uDrawCalls += other.uDrawCalls;
        uMeshes += other.uMeshes;
        uCopies += other.uCopies;
        uTriangles += other.uTriangles;
        return *this;
    }
};

// All methods and the destructor need the OpenGL context to be alive.
class CSceneRenderer
{
public:
    CSceneRenderer() = default;
    ~CSceneRenderer();

    CSceneRenderer(const CSceneRenderer&) = delete;
    CSceneRenderer& operator=(const CSceneRenderer&) = delete;

    // Compiles the shaders. Returns false and logs the reason.
    bool Create();

    // Removes all meshes and textures; the shaders stay.
    void Clear();

    // True after Create succeeded.
    bool IsCreated() const
    {
        return !m_program.IsEmpty();
    }

    // An image with normals is lit with them, see Draw. A blended image lets what
    // lies behind shine through.
    std::size_t AddTexture(const formats::SImage& image);

    // vecSurfaces has one entry per part of the mesh. The mesh is not drawn
    // before it has instances. Returns its number. An overlay lies on other
    // meshes, like paint: it is drawn after them, its triangles cover each other
    // in the order of the mesh, and it hides nothing drawn later. Its parts that
    // look alike are joined to be drawn at once, where no overlapping parts change
    // their order; between the copies of an overlay the order may change.
    std::size_t AddModel(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces, bool bOverlay = false);

    // Draws the flat terrain objects from above into the ground tiles, which
    // cover the surfaces with bGround. mesh holds all objects in world
    // coordinates, vecSurfaces has one entry per part, objects lists their parts
    // in the order of drawing. The tiles cover the square of the terrain with
    // the lower left corner and the width. The textures of the surfaces have to
    // be added before.
    void SetGround(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces, std::span<const STerrainObject> objects,
                   const SVector2& corner, float flWidth);

    // Draws the ground tiles that are missing for an eye flAboveGround over the
    // ground, a few at a time, or with bAll all of them. The style is that of
    // the Draw that follows; after it changed, all are drawn at once. Leaves the
    // bound target as it is. Returns the tiles drawn.
    std::size_t UpdateGround(const SVector3& eye, float flAboveGround, ERenderStyle eStyle, bool bAll);

    // Gives every part of a model the color, for example after the user chose
    // another one. Parts with a texture show it in the flat style only.
    void SetColor(std::size_t uModel, const SVector3& color);

    // Replaces the copies of a mesh. Each matrix may rotate, move and scale
    // evenly.
    void SetInstances(std::size_t uModel, const std::vector<SMatrix4>& vecTransforms);

    // lightDirection points from the surface towards the light. Both sides of a
    // triangle are lit, because the winding of the models is not known. bRelief
    // lights textures with normals by their relief, in the textured style.
    // After the copies or colors of a mesh that is no overlay changed, the next
    // call first puts the opaque parts of all copies together again, which takes
    // up to a few hundred milliseconds in a large world.
    SDrawCounts Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, ERenderStyle eStyle,
                     bool bWireframe, const SFog& fog = {}, bool bRelief = true) const;

    // Fills the picture with the sky. Call before Draw.
    SDrawCounts DrawSky(const SSkyView& sky) const;

    // A set of lines that is filled and drawn on its own. Returns its number.
    // Clear removes all sets.
    std::size_t AddLineSet();

    // Replaces the lines of the set uSet, two points per line. An unknown set
    // is ignored.
    void SetLines(std::size_t uSet, const std::vector<SVector3>& vecPoints);

    // Draws the edges of all triangles in one color onto what Draw has drawn,
    // hidden by whatever lies in front of them. Surfaces with bGround and
    // overlays are left out. Call after Draw.
    SDrawCounts DrawEdges(const SMatrix4& viewProjection, const SVector3& color) const;

    // Draws the lines of the set uSet in one color, hidden by whatever lies in
    // front of them.
    SDrawCounts DrawLines(std::size_t uSet, const SMatrix4& viewProjection, const SVector3& color) const;

private:
    struct SModel
    {
        CVertexArray vertexArray;
        CBuffer vertices;
        CBuffer instances;
        int iInstanceCount = 0;
        std::vector<SMeshPart> vecParts;
        std::vector<SSurface> vecSurfaces;
        // Per part: its texture stops at the edges instead of repeating.
        std::vector<bool> vecClamped;
        bool bOverlay = false;
        // Kept to build the batch from; empty for overlays.
        std::vector<SMeshVertex> vecVertices;
        std::vector<SMatrix4> vecTransforms;
    };

    // What Draw has set so far, so that it sets only what changes.
    struct SBound;

    // A part of a model that is not an overlay, in the order of drawing.
    struct SPartRef
    {
        std::size_t uTexture;
        bool bClamped;
        std::size_t uModel;
        std::size_t uPart;
    };

    // Fills the vertex buffer and the vertex array of model.
    static void CreateVertexArray(SModel& model, const std::vector<SMeshVertex>& vecVertices);
    // Puts m_vecSortedParts in order, if parts were added.
    void SortParts() const;
    // Builds the batch again if it is outdated.
    void PrepareBatch() const;
    // True if what lies behind the surface shines through, in the styles that
    // show textures.
    bool IsBlended(const SSurface& surface) const;
    // Puts the opaque parts of all copies of all models but overlays into
    // m_batch, placed by their copies, one part per texture or, without a
    // texture, per color.
    void BuildBatch() const;

    // Draws all copies of one mesh with the program already set up: either its
    // blended parts or all others.
    SDrawCounts DrawModel(const SModel& model, const SRenderState& state, ERenderStyle eStyle, bool bRelief,
                          bool bBlended, SBound& bound) const;
    // Draws all copies of the part uPart, if it is blended as bBlended says.
    // state is applied first, unless it is applied already.
    SDrawCounts DrawPart(const SModel& model, std::size_t uPart, const SRenderState& state, ERenderStyle eStyle,
                         bool bRelief, bool bBlended, SBound& bound) const;
    // The textures as the ground tiles need them.
    STileTextures GetTileTextures() const;

    CShaderProgram m_program;
    // Reads a texture without mixing in the opposite edge. Without it textures
    // repeat.
    CSampler m_clampSampler;
    std::vector<CTexture> m_vecTextures;
    // One per texture, empty for those without relief.
    std::vector<CTexture> m_vecNormalTextures;
    // One per texture: it is mixed with what lies behind.
    std::vector<bool> m_vecBlendedTextures;
    // One per texture: what it shows in the style with colors only.
    std::vector<SVector3> m_vecTextureColors;
    std::vector<SModel> m_vecModels;
    // The parts of all models but overlays, sorted by texture before Draw
    // needs them, so that the texture changes as seldom as possible. As they
    // write the depth, their order shows only where two lie in one place.
    mutable std::vector<SPartRef> m_vecSortedParts;
    mutable bool m_bPartsSorted = true;
    // One model with one copy that draws what BuildBatch put together, so that
    // all opaque parts of one texture take one draw call. Built again before
    // Draw after the copies or colors of a model but an overlay changed.
    mutable SModel m_batch;
    mutable bool m_bBatchBuilt = false;
    int m_iViewProjectionLocation = -1;
    int m_iLightLocation = -1;
    int m_iColorLocation = -1;
    int m_iFlatLocation = -1;
    int m_iTexturedLocation = -1;
    int m_iColorsOnlyLocation = -1;
    int m_iFogColorLocation = -1;
    int m_iFogHalfLocation = -1;
    int m_iEyeLocation = -1;
    int m_iReliefLocation = -1;
    int m_iBlendedLocation = -1;
    int m_iOpacityLocation = -1;
    int m_iGroundLocation = -1;
    int m_iGroundCornerLocation = -1;
    int m_iGroundWidthLocation = -1;
    int m_iGroundIndexSizeLocation = -1;
    int m_iGroundTileLocation = -1;
    CTerrainTiles m_groundTiles;

    CShaderProgram m_skyProgram;
    // The sky needs no vertex data, but OpenGL wants a vertex array.
    CVertexArray m_skyVertexArray;
    // Looked up once: a lookup each frame waits for the driver.
    struct SSkyLocations
    {
        int iForward = -1;
        int iRight = -1;
        int iUp = -1;
        int iHorizonColor = -1;
        int iHeight = -1;
        int iRepeat = -1;
        int iOffset = -1;
        int iHaze = -1;
        int iTextured = -1;
    };
    SSkyLocations m_skyLocations;

    struct SLineSet
    {
        CVertexArray vertexArray;
        CBuffer points;
        int iPointCount = 0;
    };

    CShaderProgram m_edgeProgram;
    int m_iEdgeViewProjectionLocation = -1;
    int m_iEdgeColorLocation = -1;
    CShaderProgram m_lineProgram;
    int m_iLineViewProjectionLocation = -1;
    int m_iLineColorLocation = -1;
    std::vector<SLineSet> m_vecLineSets;
};

} // namespace amber
