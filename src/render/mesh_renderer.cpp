/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mesh_renderer.cpp
 * Purpose: Shader and buffer handling of the mesh renderer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/mesh_renderer.hpp"

#include "core/log.hpp"

#include <array>
#include <cstddef>

namespace amber
{

namespace
{

constexpr const char* VERTEX_SHADER = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
uniform mat4 uViewProjection;
out vec3 vNormal;
void main()
{
    vNormal = aNormal;
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}
)";

constexpr const char* FRAGMENT_SHADER = R"(#version 460 core
in vec3 vNormal;
uniform vec3 uLightDirection;
uniform vec3 uColor;
out vec4 fragmentColor;
void main()
{
    float diffuse = abs(dot(normalize(vNormal), uLightDirection));
    fragmentColor = vec4(uColor * (0.25 + 0.75 * diffuse), 1.0);
}
)";

constexpr GLsizei LOG_SIZE = 1024;

// Returns 0 on failure.
GLuint CompileShader(GLenum eType, const char* szSource)
{
    const GLuint uShader = gl::CreateShader(eType);
    gl::ShaderSource(uShader, 1, &szSource, nullptr);
    gl::CompileShader(uShader);

    GLint iStatus = GL_FALSE;
    gl::GetShaderiv(uShader, GL_COMPILE_STATUS, &iStatus);
    if (iStatus != GL_TRUE)
    {
        std::array<char, LOG_SIZE> szLog{};
        gl::GetShaderInfoLog(uShader, LOG_SIZE, nullptr, szLog.data());
        LogError("Shader compilation failed: {}", szLog.data());
        gl::DeleteShader(uShader);
        return 0;
    }
    return uShader;
}

} // namespace

CMeshRenderer::~CMeshRenderer()
{
    DeleteMesh();
    if (m_uProgram != 0)
    {
        gl::DeleteProgram(m_uProgram);
    }
}

bool CMeshRenderer::Create()
{
    const GLuint uVertexShader = CompileShader(GL_VERTEX_SHADER, VERTEX_SHADER);
    const GLuint uFragmentShader = CompileShader(GL_FRAGMENT_SHADER, FRAGMENT_SHADER);
    if (uVertexShader == 0 || uFragmentShader == 0)
    {
        // Deleting 0 is allowed and does nothing.
        gl::DeleteShader(uVertexShader);
        gl::DeleteShader(uFragmentShader);
        return false;
    }

    m_uProgram = gl::CreateProgram();
    gl::AttachShader(m_uProgram, uVertexShader);
    gl::AttachShader(m_uProgram, uFragmentShader);
    gl::LinkProgram(m_uProgram);
    // The program keeps what it needs.
    gl::DeleteShader(uVertexShader);
    gl::DeleteShader(uFragmentShader);

    GLint iStatus = GL_FALSE;
    gl::GetProgramiv(m_uProgram, GL_LINK_STATUS, &iStatus);
    if (iStatus != GL_TRUE)
    {
        std::array<char, LOG_SIZE> szLog{};
        gl::GetProgramInfoLog(m_uProgram, LOG_SIZE, nullptr, szLog.data());
        LogError("Shader linking failed: {}", szLog.data());
        return false;
    }

    m_iViewProjectionLocation = gl::GetUniformLocation(m_uProgram, "uViewProjection");
    m_iLightLocation = gl::GetUniformLocation(m_uProgram, "uLightDirection");
    m_iColorLocation = gl::GetUniformLocation(m_uProgram, "uColor");
    return true;
}

void CMeshRenderer::Upload(const std::vector<SMeshVertex>& vecVertices)
{
    DeleteMesh();
    if (vecVertices.empty())
    {
        return;
    }

    gl::CreateBuffers(1, &m_uBuffer);
    gl::NamedBufferStorage(m_uBuffer, static_cast<GLsizeiptr>(vecVertices.size() * sizeof(SMeshVertex)),
                           vecVertices.data(), 0);

    gl::CreateVertexArrays(1, &m_uVertexArray);
    gl::VertexArrayVertexBuffer(m_uVertexArray, 0, m_uBuffer, 0, sizeof(SMeshVertex));
    const std::array<GLuint, 2> uOffsets = {offsetof(SMeshVertex, position), offsetof(SMeshVertex, normal)};
    for (GLuint uAttribute = 0; uAttribute < uOffsets.size(); ++uAttribute)
    {
        gl::EnableVertexArrayAttrib(m_uVertexArray, uAttribute);
        gl::VertexArrayAttribFormat(m_uVertexArray, uAttribute, 3, GL_FLOAT, GL_FALSE, uOffsets[uAttribute]);
        gl::VertexArrayAttribBinding(m_uVertexArray, uAttribute, 0);
    }

    m_iVertexCount = static_cast<GLsizei>(vecVertices.size());
}

void CMeshRenderer::Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, bool bWireframe) const
{
    if (m_iVertexCount == 0)
    {
        return;
    }

    gl::Enable(GL_DEPTH_TEST);
    gl::PolygonMode(GL_FRONT_AND_BACK, bWireframe ? GL_LINE : GL_FILL);
    gl::UseProgram(m_uProgram);
    gl::UniformMatrix4fv(m_iViewProjectionLocation, 1, GL_FALSE, viewProjection.flValues.data());
    gl::Uniform3f(m_iLightLocation, lightDirection.flX, lightDirection.flY, lightDirection.flZ);
    gl::Uniform3f(m_iColorLocation, 0.95F, 0.68F, 0.28F); // amber
    gl::BindVertexArray(m_uVertexArray);
    gl::DrawArrays(GL_TRIANGLES, 0, m_iVertexCount);
}

void CMeshRenderer::DeleteMesh()
{
    if (m_uVertexArray != 0)
    {
        gl::DeleteVertexArrays(1, &m_uVertexArray);
        m_uVertexArray = 0;
    }
    if (m_uBuffer != 0)
    {
        gl::DeleteBuffers(1, &m_uBuffer);
        m_uBuffer = 0;
    }
    m_iVertexCount = 0;
}

} // namespace amber
