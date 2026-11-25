/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_renderer.hpp
 * Purpose: Draws one untextured mesh with simple lighting. Owns the shader and
 *          the vertex buffer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/matrix.hpp"
#include "render/gl/gl_loader.hpp"
#include "render/mesh_data.hpp"

#include <vector>

namespace amber
{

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

    // Replaces the mesh. Three vertices form a triangle.
    void Upload(const std::vector<SMeshVertex>& vecVertices);

    // lightDirection points from the surface towards the light. Both sides of a
    // triangle are lit, because the winding of the models is not known.
    void Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, bool bWireframe) const;

private:
    void DeleteMesh();

    GLuint m_uProgram = 0;
    GLuint m_uVertexArray = 0;
    GLuint m_uBuffer = 0;
    GLsizei m_iVertexCount = 0;
    GLint m_iViewProjectionLocation = -1;
    GLint m_iLightLocation = -1;
    GLint m_iColorLocation = -1;
};

} // namespace amber
