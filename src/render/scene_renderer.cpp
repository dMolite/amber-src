/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_renderer.cpp
 * Purpose: Shader, buffer and texture handling of the scene renderer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/scene_renderer.hpp"

#include "core/log.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>

namespace amber
{

namespace
{

// The matrix of an instance takes the locations 3 to 6.
constexpr const char* VERTEX_SHADER = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTextureCoordinate;
layout(location = 3) in mat4 aModel;
uniform mat4 uViewProjection;
out vec3 vPosition;
out vec3 vNormal;
out vec2 vTextureCoordinate;
void main()
{
    vec4 position = aModel * vec4(aPosition, 1.0);
    vPosition = position.xyz;
    // Valid because the matrices scale evenly.
    vNormal = mat3(aModel) * aNormal;
    vTextureCoordinate = aTextureCoordinate;
    gl_Position = uViewProjection * position;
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

constexpr GLuint VERTEX_BINDING = 0;
constexpr GLuint INSTANCE_BINDING = 1;
constexpr GLuint FIRST_MATRIX_LOCATION = 3;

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

void AddAttribute(GLuint uVertexArray, GLuint uLocation, GLint iComponents, std::size_t uOffset, GLuint uBinding)
{
    gl::EnableVertexArrayAttrib(uVertexArray, uLocation);
    gl::VertexArrayAttribFormat(uVertexArray, uLocation, iComponents, GL_FLOAT, GL_FALSE, static_cast<GLuint>(uOffset));
    gl::VertexArrayAttribBinding(uVertexArray, uLocation, uBinding);
}

} // namespace

CSceneRenderer::~CSceneRenderer()
{
    Clear();
    if (m_uProgram != 0)
    {
        gl::DeleteProgram(m_uProgram);
    }
}

bool CSceneRenderer::Create()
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

void CSceneRenderer::Clear()
{
    for (const SModel& model : m_vecModels)
    {
        gl::DeleteVertexArrays(1, &model.uVertexArray);
        gl::DeleteBuffers(1, &model.uBuffer);
        gl::DeleteBuffers(1, &model.uInstanceBuffer);
    }
    m_vecModels.clear();
    if (!m_vecTextures.empty())
    {
        gl::DeleteTextures(static_cast<GLsizei>(m_vecTextures.size()), m_vecTextures.data());
        m_vecTextures.clear();
    }
}

std::size_t CSceneRenderer::AddTexture(const formats::SImage& image)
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

    m_vecTextures.push_back(uTexture);
    return m_vecTextures.size() - 1;
}

std::size_t CSceneRenderer::AddModel(const SMesh& mesh, const std::vector<SSurface>& vecSurfaces)
{
    SModel model;
    if (!mesh.vecVertices.empty() && vecSurfaces.size() == mesh.vecParts.size())
    {
        model.vecParts = mesh.vecParts;
        model.vecSurfaces = vecSurfaces;

        gl::CreateBuffers(1, &model.uBuffer);
        gl::NamedBufferStorage(model.uBuffer, static_cast<GLsizeiptr>(mesh.vecVertices.size() * sizeof(SMeshVertex)),
                               mesh.vecVertices.data(), 0);

        gl::CreateVertexArrays(1, &model.uVertexArray);
        const GLuint uArray = model.uVertexArray;
        gl::VertexArrayVertexBuffer(uArray, VERTEX_BINDING, model.uBuffer, 0, sizeof(SMeshVertex));
        AddAttribute(uArray, 0, 3, offsetof(SMeshVertex, position), VERTEX_BINDING);
        AddAttribute(uArray, 1, 3, offsetof(SMeshVertex, normal), VERTEX_BINDING);
        AddAttribute(uArray, 2, 2, offsetof(SMeshVertex, textureCoordinate), VERTEX_BINDING);
        // One attribute per column of the matrix, advancing once per instance.
        for (GLuint uColumn = 0; uColumn < 4; ++uColumn)
        {
            AddAttribute(uArray, FIRST_MATRIX_LOCATION + uColumn, 4, std::size_t{uColumn} * 4 * sizeof(float),
                         INSTANCE_BINDING);
        }
        gl::VertexArrayBindingDivisor(uArray, INSTANCE_BINDING, 1);
    }
    m_vecModels.push_back(std::move(model));
    return m_vecModels.size() - 1;
}

void CSceneRenderer::SetInstances(std::size_t uModel, const std::vector<SMatrix4>& vecTransforms)
{
    if (uModel >= m_vecModels.size() || m_vecModels[uModel].uVertexArray == 0)
    {
        return;
    }
    SModel& model = m_vecModels[uModel];
    // Buffers have a fixed size, so a new one replaces the old one.
    gl::DeleteBuffers(1, &model.uInstanceBuffer);
    model.uInstanceBuffer = 0;
    model.iInstanceCount = static_cast<GLsizei>(vecTransforms.size());
    if (vecTransforms.empty())
    {
        return;
    }
    gl::CreateBuffers(1, &model.uInstanceBuffer);
    gl::NamedBufferStorage(model.uInstanceBuffer, static_cast<GLsizeiptr>(vecTransforms.size() * sizeof(SMatrix4)),
                           vecTransforms.data(), 0);
    gl::VertexArrayVertexBuffer(model.uVertexArray, INSTANCE_BINDING, model.uInstanceBuffer, 0, sizeof(SMatrix4));
}

void CSceneRenderer::Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, ERenderStyle eStyle,
                          bool bWireframe) const
{
    gl::Enable(GL_DEPTH_TEST);
    gl::PolygonMode(GL_FRONT_AND_BACK, bWireframe ? GL_LINE : GL_FILL);
    gl::UseProgram(m_uProgram);
    gl::UniformMatrix4fv(m_iViewProjectionLocation, 1, GL_FALSE, viewProjection.flValues.data());
    gl::Uniform3f(m_iLightLocation, lightDirection.flX, lightDirection.flY, lightDirection.flZ);
    const bool bFlat = eStyle == ERenderStyle::FLAT;
    gl::Uniform1i(m_iFlatLocation, bFlat ? 1 : 0);

    for (const SModel& model : m_vecModels)
    {
        if (model.iInstanceCount == 0)
        {
            continue;
        }
        gl::BindVertexArray(model.uVertexArray);
        for (std::size_t i = 0; i < model.vecParts.size(); ++i)
        {
            const SSurface& surface = model.vecSurfaces[i];
            const SVector3 colour = bFlat ? AMBER : surface.colour;
            gl::Uniform3f(m_iColorLocation, colour.flX, colour.flY, colour.flZ);
            const bool bTextured = !bFlat && surface.uTexture < m_vecTextures.size();
            gl::Uniform1i(m_iTexturedLocation, bTextured ? 1 : 0);
            if (bTextured)
            {
                gl::BindTextureUnit(0, m_vecTextures[surface.uTexture]);
            }
            gl::DrawArraysInstanced(GL_TRIANGLES, static_cast<GLint>(model.vecParts[i].uFirstVertex),
                                    static_cast<GLsizei>(model.vecParts[i].uVertexCount), model.iInstanceCount);
        }
    }
}

} // namespace amber
