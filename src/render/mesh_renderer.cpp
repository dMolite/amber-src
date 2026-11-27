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

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>

namespace amber
{

namespace
{

constexpr const char* VERTEX_SHADER = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTextureCoordinate;
uniform mat4 uViewProjection;
out vec3 vPosition;
out vec3 vNormal;
out vec2 vTextureCoordinate;
void main()
{
    vPosition = aPosition;
    vNormal = aNormal;
    vTextureCoordinate = aTextureCoordinate;
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}
)";

constexpr const char* FRAGMENT_SHADER = R"(#version 460 core
in vec3 vPosition;
in vec3 vNormal;
in vec2 vTextureCoordinate;
uniform vec3 uLightDirection;
uniform vec3 uColor;
uniform bool uFlat;
uniform bool uTextured;
layout(binding = 0) uniform sampler2D uTexture;
out vec4 fragmentColor;
void main()
{
    vec3 color = uColor;
    if (uTextured)
    {
        vec4 texel = texture(uTexture, vTextureCoordinate);
        if (texel.a < 0.5)
        {
            discard;
        }
        color = texel.rgb;
    }
    // The change of the position across the screen gives the plane of the triangle.
    vec3 normal = uFlat ? cross(dFdx(vPosition), dFdy(vPosition)) : vNormal;
    float diffuse = abs(dot(normalize(normal), uLightDirection));
    fragmentColor = vec4(color * (0.25 + 0.75 * diffuse), 1.0);
}
)";

constexpr GLsizei LOG_SIZE = 1024;
constexpr SVector3 AMBER = {0.95F, 0.68F, 0.28F};

GLuint CreateTexture(const formats::SImage& image)
{
    const auto iWidth = static_cast<GLsizei>(image.uWidth);
    const auto iHeight = static_cast<GLsizei>(image.uHeight);
    // Down to the level with 1 x 1 texel.
    const auto iLevels = static_cast<GLsizei>(std::bit_width(std::max(image.uWidth, image.uHeight)));

    GLuint uTexture = 0;
    gl::CreateTextures(GL_TEXTURE_2D, 1, &uTexture);
    gl::TextureStorage2D(uTexture, iLevels, GL_RGBA8, iWidth, iHeight);
    gl::TextureSubImage2D(uTexture, 0, 0, 0, iWidth, iHeight, GL_RGBA, GL_UNSIGNED_BYTE, image.vecRgba.data());
    gl::GenerateTextureMipmap(uTexture);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return uTexture;
}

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
    m_iFlatLocation = gl::GetUniformLocation(m_uProgram, "uFlat");
    m_iTexturedLocation = gl::GetUniformLocation(m_uProgram, "uTextured");
    return true;
}

void CMeshRenderer::Upload(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces)
{
    DeleteMesh();
    const std::vector<SMeshVertex>& vecVertices = mesh.vecVertices;
    if (vecVertices.empty() || vecSurfaces.size() != mesh.vecParts.size())
    {
        return;
    }

    for (std::size_t i = 0; i < mesh.vecParts.size(); ++i)
    {
        const SMeshPart& part = mesh.vecParts[i];
        const formats::SImage* pImage = vecSurfaces[i].pImage;
        m_vecParts.push_back({static_cast<GLint>(part.uFirstVertex), static_cast<GLsizei>(part.uVertexCount),
                              vecSurfaces[i].colour, pImage != nullptr ? CreateTexture(*pImage) : 0});
    }

    gl::CreateBuffers(1, &m_uBuffer);
    gl::NamedBufferStorage(m_uBuffer, static_cast<GLsizeiptr>(vecVertices.size() * sizeof(SMeshVertex)),
                           vecVertices.data(), 0);

    gl::CreateVertexArrays(1, &m_uVertexArray);
    gl::VertexArrayVertexBuffer(m_uVertexArray, 0, m_uBuffer, 0, sizeof(SMeshVertex));
    const std::array<GLuint, 3> uOffsets = {offsetof(SMeshVertex, position), offsetof(SMeshVertex, normal),
                                            offsetof(SMeshVertex, textureCoordinate)};
    const std::array<GLint, 3> iComponents = {3, 3, 2};
    for (GLuint uAttribute = 0; uAttribute < uOffsets.size(); ++uAttribute)
    {
        gl::EnableVertexArrayAttrib(m_uVertexArray, uAttribute);
        gl::VertexArrayAttribFormat(m_uVertexArray, uAttribute, iComponents[uAttribute], GL_FLOAT, GL_FALSE,
                                    uOffsets[uAttribute]);
        gl::VertexArrayAttribBinding(m_uVertexArray, uAttribute, 0);
    }
}

void CMeshRenderer::Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, ERenderStyle eStyle,
                         bool bWireframe) const
{
    if (m_vecParts.empty())
    {
        return;
    }

    gl::Enable(GL_DEPTH_TEST);
    gl::PolygonMode(GL_FRONT_AND_BACK, bWireframe ? GL_LINE : GL_FILL);
    gl::UseProgram(m_uProgram);
    gl::UniformMatrix4fv(m_iViewProjectionLocation, 1, GL_FALSE, viewProjection.flValues.data());
    gl::Uniform3f(m_iLightLocation, lightDirection.flX, lightDirection.flY, lightDirection.flZ);
    const bool bFlat = eStyle == ERenderStyle::FLAT;
    gl::Uniform1i(m_iFlatLocation, bFlat ? 1 : 0);
    gl::BindVertexArray(m_uVertexArray);
    for (const SPart& part : m_vecParts)
    {
        const SVector3 colour = bFlat ? AMBER : part.colour;
        gl::Uniform3f(m_iColorLocation, colour.flX, colour.flY, colour.flZ);
        const bool bTextured = !bFlat && part.uTexture != 0;
        gl::Uniform1i(m_iTexturedLocation, bTextured ? 1 : 0);
        if (bTextured)
        {
            gl::BindTextureUnit(0, part.uTexture);
        }
        gl::DrawArrays(GL_TRIANGLES, part.iFirstVertex, part.iVertexCount);
    }
}

void CMeshRenderer::DeleteMesh()
{
    for (const SPart& part : m_vecParts)
    {
        if (part.uTexture != 0)
        {
            gl::DeleteTextures(1, &part.uTexture);
        }
    }
    m_vecParts.clear();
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
}

} // namespace amber
