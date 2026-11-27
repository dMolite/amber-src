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
#include "render/gl/gl_loader.hpp"
#include "render/mesh_data.hpp"

#include <cstddef>
#include <vector>

namespace amber
{

constexpr std::size_t NO_TEXTURE = static_cast<std::size_t>(-1);

// Look of one part of a mesh in the textured view.
struct SSurface
{
    // Used if there is no texture, channels 0 to 1.
    SVector3 colour;
    // Number returned by AddTexture, or NO_TEXTURE.
    std::size_t uTexture = NO_TEXTURE;
};

enum class ERenderStyle
{
    // One colour, every triangle evenly lit.
    FLAT,
    // Textures and colours of the materials, smoothly lit.
    TEXTURED,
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

    // Removes all meshes and textures.
    void Clear();

    std::size_t AddTexture(const formats::SImage& image);

    // vecSurfaces has one entry per part of the mesh. The mesh is not drawn
    // before it has instances. Returns its number.
    std::size_t AddModel(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces);

    // Replaces the copies of a mesh. Each matrix may rotate, move and scale
    // evenly.
    void SetInstances(std::size_t uModel, const std::vector<SMatrix4>& vecTransforms);

    // lightDirection points from the surface towards the light. Both sides of a
    // triangle are lit, because the winding of the models is not known.
    void Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, ERenderStyle eStyle,
              bool bWireframe) const;

private:
    struct SModel
    {
        GLuint uVertexArray = 0;
        GLuint uBuffer = 0;
        GLuint uInstanceBuffer = 0;
        GLsizei iInstanceCount = 0;
        std::vector<SMeshPart> vecParts;
        std::vector<SSurface> vecSurfaces;
    };

    GLuint m_uProgram = 0;
    std::vector<GLuint> m_vecTextures;
    std::vector<SModel> m_vecModels;
    GLint m_iViewProjectionLocation = -1;
    GLint m_iLightLocation = -1;
    GLint m_iColorLocation = -1;
    GLint m_iFlatLocation = -1;
    GLint m_iTexturedLocation = -1;
};

} // namespace amber
