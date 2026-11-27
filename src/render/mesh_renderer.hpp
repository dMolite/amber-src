/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_renderer.hpp
 * Purpose: Draws one mesh, flat shaded or textured, with simple lighting. Owns
 *          the shader, the vertex buffer and the textures of the mesh.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/texture.hpp"
#include "math/matrix.hpp"
#include "render/gl/gl_loader.hpp"
#include "render/mesh_data.hpp"

#include <vector>

namespace amber
{

// Look of one part of a mesh in the textured view.
struct SSurface
{
    // Used if there is no image, channels 0 to 1.
    SVector3 colour;
    // nullptr if the part has no texture. Only read during Upload.
    const formats::SImage* pImage;
};

enum class ERenderStyle
{
    // One colour, every triangle evenly lit.
    FLAT,
    // Textures and colours of the material, smoothly lit.
    TEXTURED,
};

// All methods and the destructor need the OpenGL context to be alive.
class CMeshRenderer
{
public:
    CMeshRenderer() = default;
    ~CMeshRenderer();

    CMeshRenderer(const CMeshRenderer&) = delete;
    CMeshRenderer& operator=(const CMeshRenderer&) = delete;

    // Compiles the shaders. Returns false and logs the reason.
    bool Create();

    // Replaces the mesh. vecSurfaces has one entry per part of the mesh.
    void Upload(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces);

    // lightDirection points from the surface towards the light. Both sides of a
    // triangle are lit, because the winding of the models is not known.
    void Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, ERenderStyle eStyle,
              bool bWireframe) const;

private:
    struct SPart
    {
        GLint iFirstVertex;
        GLsizei iVertexCount;
        SVector3 colour;
        // 0 if the part has no texture.
        GLuint uTexture;
    };

    void DeleteMesh();

    GLuint m_uProgram = 0;
    GLuint m_uVertexArray = 0;
    GLuint m_uBuffer = 0;
    std::vector<SPart> m_vecParts;
    GLint m_iViewProjectionLocation = -1;
    GLint m_iLightLocation = -1;
    GLint m_iColorLocation = -1;
    GLint m_iFlatLocation = -1;
    GLint m_iTexturedLocation = -1;
};

} // namespace amber
