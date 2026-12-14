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
#include "render/texture.hpp"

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
uniform vec3 uFogColor;
uniform float uFogHalf;
uniform vec3 uEye;
uniform bool uRelief;
uniform bool uBlended;
uniform float uOpacity;
layout(binding = 0) uniform sampler2D uTexture;
layout(binding = 1) uniform sampler2D uNormals;
out vec4 fragmentColor;
// Brightness from a texel of the relief. surface is the normal of the surface
// without relief, on the side that is seen.
float ReliefLight(vec3 surface)
{
    // The directions in which the texture coordinates grow, from the changes of
    // position and coordinate across the screen.
    vec3 positionX = dFdx(vPosition);
    vec3 positionY = dFdy(vPosition);
    vec2 coordinateX = dFdx(vTextureCoordinate);
    vec2 coordinateY = dFdy(vTextureCoordinate);
    float side = sign(coordinateX.x * coordinateY.y - coordinateY.x * coordinateX.y);
    vec3 alongU = side * (positionX * coordinateY.y - positionY * coordinateX.y);
    vec3 alongV = side * (positionY * coordinateX.x - positionX * coordinateY.x);
    alongU -= surface * dot(surface, alongU);
    alongV -= surface * dot(surface, alongV);

    // A light behind the surface counts like its mirror image in front of it, so
    // that flat texels look as without relief.
    vec3 light = uLightDirection - 2.0 * min(dot(surface, uLightDirection), 0.0) * surface;
    // Without a usable direction the coordinates do not change here.
    if (dot(alongU, alongU) == 0.0 || dot(alongV, alongV) == 0.0)
    {
        return dot(surface, light);
    }
    vec3 relief = (texture(uNormals, vTextureCoordinate).xyz * 255.0 - 128.0) / 127.0;
    vec3 normal = normalize(alongU) * relief.x + normalize(alongV) * relief.y + surface * relief.z;
    return max(dot(normalize(normal), light), 0.0);
}
void main()
{
    vec3 color = uColor;
    float opacity = uOpacity;
    if (uTextured)
    {
        vec4 texel = texture(uTexture, vTextureCoordinate);
        if (uBlended ? texel.a == 0.0 : texel.a < 0.5)
        {
            discard;
        }
        color = texel.rgb;
        opacity = uBlended ? texel.a : 1.0;
    }
    // The change of the position across the screen gives the plane of the triangle.
    vec3 normal = uFlat ? cross(dFdx(vPosition), dFdy(vPosition)) : vNormal;
    float diffuse = abs(dot(normalize(normal), uLightDirection));
    if (uRelief)
    {
        // This one always points towards the eye.
        vec3 facing = cross(dFdx(vPosition), dFdy(vPosition));
        vec3 surface = normalize(normal);
        diffuse = ReliefLight(dot(surface, facing) < 0.0 ? -surface : surface);
    }
    vec3 lit = color * (0.25 + 0.75 * diffuse);
    if (uFogHalf > 0.0)
    {
        float fog = 1.0 - exp2(-distance(vPosition, uEye) / uFogHalf);
        lit = mix(lit, uFogColor, fog);
    }
    fragmentColor = vec4(lit, opacity);
}
)";

// One triangle that covers the whole picture.
constexpr const char* SKY_VERTEX_SHADER = R"(#version 460 core
uniform vec3 uForward;
uniform vec3 uRight;
uniform vec3 uUp;
out vec3 vRay;
void main()
{
    vec2 corner = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);
    vRay = uForward + corner.x * uRight + corner.y * uUp;
    gl_Position = vec4(corner, 0.0, 1.0);
}
)";

constexpr const char* SKY_FRAGMENT_SHADER = R"(#version 460 core
in vec3 vRay;
uniform vec3 uHorizonColor;
uniform float uHeight;
uniform float uRepeat;
uniform vec2 uOffset;
uniform vec2 uHaze;
uniform bool uTextured;
layout(binding = 0) uniform sampler2D uTexture;
out vec4 fragmentColor;
void main()
{
    vec3 ray = normalize(vRay);
    vec3 color = uHorizonColor;
    if (uTextured && ray.z > 0.001)
    {
        // Where the ray meets the layer of clouds.
        vec2 position = ray.xy * (uHeight / ray.z) + uOffset;
        vec3 clouds = texture(uTexture, position / uRepeat).rgb;
        color = mix(uHorizonColor, clouds, smoothstep(uHaze.x, uHaze.y, ray.z));
    }
    fragmentColor = vec4(color, 1.0);
}
)";

constexpr const char* LINE_VERTEX_SHADER = R"(#version 460 core
layout(location = 0) in vec3 aPosition;
uniform mat4 uViewProjection;
void main()
{
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}
)";

constexpr const char* LINE_FRAGMENT_SHADER = R"(#version 460 core
uniform vec3 uColor;
out vec4 fragmentColor;
void main()
{
    fragmentColor = vec4(uColor, 1.0);
}
)";

constexpr GLsizei LOG_SIZE = 1024;
constexpr SVector3 AMBER = {0.95F, 0.68F, 0.28F};

constexpr GLuint VERTEX_BINDING = 0;
constexpr GLuint INSTANCE_BINDING = 1;
constexpr GLuint FIRST_MATRIX_LOCATION = 3;

// Brings overlays in front of what they lie on, by a few steps of the depth
// buffer and so at every distance.
constexpr float OVERLAY_OFFSET_SLOPE = -1.0F;
constexpr float OVERLAY_OFFSET_STEPS = -4.0F;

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

// Returns 0 on failure. szName labels the program for debuggers and the log,
// which also tells its number, as the messages of the driver use it.
GLuint BuildProgram(const char* szName, const char* szVertexShader, const char* szFragmentShader)
{
    const GLuint uVertexShader = CompileShader(GL_VERTEX_SHADER, szVertexShader);
    const GLuint uFragmentShader = CompileShader(GL_FRAGMENT_SHADER, szFragmentShader);
    if (uVertexShader == 0 || uFragmentShader == 0)
    {
        // Deleting 0 is allowed and does nothing.
        gl::DeleteShader(uVertexShader);
        gl::DeleteShader(uFragmentShader);
        return 0;
    }

    const GLuint uProgram = gl::CreateProgram();
    gl::AttachShader(uProgram, uVertexShader);
    gl::AttachShader(uProgram, uFragmentShader);
    gl::LinkProgram(uProgram);
    // The program keeps what it needs.
    gl::DeleteShader(uVertexShader);
    gl::DeleteShader(uFragmentShader);

    GLint iStatus = GL_FALSE;
    gl::GetProgramiv(uProgram, GL_LINK_STATUS, &iStatus);
    if (iStatus != GL_TRUE)
    {
        std::array<char, LOG_SIZE> szLog{};
        gl::GetProgramInfoLog(uProgram, LOG_SIZE, nullptr, szLog.data());
        LogError("Shader linking failed: {}", szLog.data());
        gl::DeleteProgram(uProgram);
        return 0;
    }
    gl::ObjectLabel(GL_PROGRAM, uProgram, -1, szName);
    LogDebug("Shader program {} is '{}'", uProgram, szName);
    return uProgram;
}

void SetVector(GLuint uProgram, const char* szName, const SVector3& value)
{
    gl::Uniform3f(gl::GetUniformLocation(uProgram, szName), value.flX, value.flY, value.flZ);
}

// A texture with all its smaller versions from four bytes per texel.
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
    // Deleting 0 does nothing, but the functions are only loaded with a context.
    if (m_uProgram != 0)
    {
        gl::DeleteProgram(m_uProgram);
    }
    if (m_uClampSampler != 0)
    {
        gl::DeleteSamplers(1, &m_uClampSampler);
    }
    if (m_uSkyProgram != 0)
    {
        gl::DeleteProgram(m_uSkyProgram);
        gl::DeleteVertexArrays(1, &m_uSkyVertexArray);
    }
    if (m_uLineProgram != 0)
    {
        gl::DeleteProgram(m_uLineProgram);
        gl::DeleteVertexArrays(1, &m_uLineVertexArray);
    }
}

bool CSceneRenderer::Create()
{
    m_uProgram = BuildProgram("scene", VERTEX_SHADER, FRAGMENT_SHADER);
    m_uSkyProgram = BuildProgram("scene sky", SKY_VERTEX_SHADER, SKY_FRAGMENT_SHADER);
    m_uLineProgram = BuildProgram("scene lines", LINE_VERTEX_SHADER, LINE_FRAGMENT_SHADER);
    if (m_uProgram == 0 || m_uSkyProgram == 0 || m_uLineProgram == 0)
    {
        return false;
    }
    // The same filtering as the textures themselves.
    gl::CreateSamplers(1, &m_uClampSampler);
    gl::SamplerParameteri(m_uClampSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl::SamplerParameteri(m_uClampSampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::SamplerParameteri(m_uClampSampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::SamplerParameteri(m_uClampSampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    gl::CreateVertexArrays(1, &m_uSkyVertexArray);
    gl::CreateVertexArrays(1, &m_uLineVertexArray);
    AddAttribute(m_uLineVertexArray, 0, 3, 0, VERTEX_BINDING);

    m_iViewProjectionLocation = gl::GetUniformLocation(m_uProgram, "uViewProjection");
    m_iLightLocation = gl::GetUniformLocation(m_uProgram, "uLightDirection");
    m_iColorLocation = gl::GetUniformLocation(m_uProgram, "uColor");
    m_iFlatLocation = gl::GetUniformLocation(m_uProgram, "uFlat");
    m_iTexturedLocation = gl::GetUniformLocation(m_uProgram, "uTextured");
    m_iFogColorLocation = gl::GetUniformLocation(m_uProgram, "uFogColor");
    m_iFogHalfLocation = gl::GetUniformLocation(m_uProgram, "uFogHalf");
    m_iEyeLocation = gl::GetUniformLocation(m_uProgram, "uEye");
    m_iReliefLocation = gl::GetUniformLocation(m_uProgram, "uRelief");
    m_iBlendedLocation = gl::GetUniformLocation(m_uProgram, "uBlended");
    m_iOpacityLocation = gl::GetUniformLocation(m_uProgram, "uOpacity");
    return true;
}

void CSceneRenderer::Clear()
{
    // Deleting the vertex array that is bound while the program is in use
    // makes the driver build the shader again for the empty state. Released
    // first, nothing is in use.
    if (m_uProgram != 0)
    {
        gl::UseProgram(0);
        gl::BindVertexArray(0);
    }
    for (const SModel& model : m_vecModels)
    {
        gl::DeleteVertexArrays(1, &model.uVertexArray);
        gl::DeleteBuffers(1, &model.uBuffer);
        gl::DeleteBuffers(1, &model.uInstanceBuffer);
    }
    m_vecModels.clear();
    SetLines({});
    if (!m_vecTextures.empty())
    {
        gl::DeleteTextures(static_cast<GLsizei>(m_vecTextures.size()), m_vecTextures.data());
        m_vecTextures.clear();
    }
    for (const GLuint uTexture : m_vecNormalTextures)
    {
        if (uTexture != 0)
        {
            gl::DeleteTextures(1, &uTexture);
        }
    }
    m_vecNormalTextures.clear();
    m_vecBlendedTextures.clear();
}

std::size_t CSceneRenderer::AddTexture(const formats::SImage& image)
{
    m_vecTextures.push_back(CreateTexture(image.uWidth, image.uHeight, image.vecRgba));
    m_vecNormalTextures.push_back(
        image.vecNormals.empty() ? 0 : CreateTexture(image.uWidth, image.uHeight, image.vecNormals));
    m_vecBlendedTextures.push_back(image.bBlended);
    return m_vecTextures.size() - 1;
}

void CSceneRenderer::SetColor(std::size_t uModel, const SVector3& color)
{
    if (uModel >= m_vecModels.size())
    {
        return;
    }
    for (SSurface& surface : m_vecModels[uModel].vecSurfaces)
    {
        surface.color = color;
    }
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
                          bool bWireframe, const SFog& fog, bool bRelief) const
{
    gl::Enable(GL_DEPTH_TEST);
    gl::PolygonMode(GL_FRONT_AND_BACK, bWireframe ? GL_LINE : GL_FILL);
    gl::UseProgram(m_uProgram);
    gl::UniformMatrix4fv(m_iViewProjectionLocation, 1, GL_FALSE, viewProjection.flValues.data());
    gl::Uniform3f(m_iLightLocation, lightDirection.flX, lightDirection.flY, lightDirection.flZ);
    const bool bFlat = eStyle == ERenderStyle::FLAT;
    gl::Uniform1i(m_iFlatLocation, bFlat ? 1 : 0);
    gl::Uniform3f(m_iFogColorLocation, fog.color.flX, fog.color.flY, fog.color.flZ);
    gl::Uniform1f(m_iFogHalfLocation, fog.flHalfDistance);
    gl::Uniform3f(m_iEyeLocation, fog.eye.flX, fog.eye.flY, fog.eye.flZ);

    for (const SModel& model : m_vecModels)
    {
        if (!model.bOverlay)
        {
            DrawModel(model, bFlat, bRelief, false);
        }
    }
    // Overlays are tested against the depth of everything else but leave it as it
    // is, so that among themselves the later triangle wins.
    gl::DepthMask(GL_FALSE);
    gl::Enable(GL_POLYGON_OFFSET_FILL);
    gl::PolygonOffset(OVERLAY_OFFSET_SLOPE, OVERLAY_OFFSET_STEPS);
    for (const SModel& model : m_vecModels)
    {
        if (model.bOverlay)
        {
            DrawModel(model, bFlat, bRelief, false);
        }
    }
    gl::Disable(GL_POLYGON_OFFSET_FILL);
    // What shines through comes last, so that everything behind it is there. It
    // is not sorted: of several such surfaces behind each other, the one drawn
    // later covers more, wherever it is.
    gl::Enable(GL_BLEND);
    gl::BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const SModel& model : m_vecModels)
    {
        if (model.bOverlay)
        {
            gl::Enable(GL_POLYGON_OFFSET_FILL);
        }
        DrawModel(model, bFlat, bRelief, true);
        gl::Disable(GL_POLYGON_OFFSET_FILL);
    }
    gl::Disable(GL_BLEND);
    // The sky repeats its texture.
    gl::BindSampler(0, 0);
    gl::BindSampler(1, 0);
    // Clearing the depth buffer needs this again.
    gl::DepthMask(GL_TRUE);
}

void CSceneRenderer::DrawModel(const SModel& model, bool bFlat, bool bRelief, bool bBlended) const
{
    if (model.iInstanceCount == 0)
    {
        return;
    }
    gl::BindVertexArray(model.uVertexArray);
    for (std::size_t i = 0; i < model.vecParts.size(); ++i)
    {
        const SSurface& surface = model.vecSurfaces[i];
        const bool bTextured = !bFlat && surface.uTexture < m_vecTextures.size();
        // A color with an opacity below 1 is mixed with what lies behind, like a
        // texture with opacities.
        const bool bPartBlended = bTextured ? m_vecBlendedTextures[surface.uTexture] : surface.flOpacity < 1.0F;
        if (bPartBlended != bBlended)
        {
            continue;
        }
        const SVector3 color = bFlat ? AMBER : surface.color;
        gl::Uniform3f(m_iColorLocation, color.flX, color.flY, color.flZ);
        gl::Uniform1i(m_iTexturedLocation, bTextured ? 1 : 0);
        gl::Uniform1i(m_iBlendedLocation, bBlended ? 1 : 0);
        gl::Uniform1f(m_iOpacityLocation, bTextured ? 1.0F : surface.flOpacity);
        if (bTextured)
        {
            gl::BindTextureUnit(0, m_vecTextures[surface.uTexture]);
        }
        const GLuint uSampler = model.vecClamped[i] ? m_uClampSampler : 0;
        gl::BindSampler(0, uSampler);
        gl::BindSampler(1, uSampler);
        const bool bShowRelief = bRelief && bTextured && m_vecNormalTextures[surface.uTexture] != 0;
        gl::Uniform1i(m_iReliefLocation, bShowRelief ? 1 : 0);
        if (bShowRelief)
        {
            gl::BindTextureUnit(1, m_vecNormalTextures[surface.uTexture]);
        }
        gl::DrawArraysInstanced(GL_TRIANGLES, static_cast<GLint>(model.vecParts[i].uFirstVertex),
                                static_cast<GLsizei>(model.vecParts[i].uVertexCount), model.iInstanceCount);
    }
}

void CSceneRenderer::DrawSky(const SSkyView& sky) const
{
    // Without a depth test nothing is written to the depth buffer either.
    gl::Disable(GL_DEPTH_TEST);
    gl::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    gl::UseProgram(m_uSkyProgram);
    SetVector(m_uSkyProgram, "uForward", sky.forward);
    SetVector(m_uSkyProgram, "uRight", sky.right);
    SetVector(m_uSkyProgram, "uUp", sky.up);
    SetVector(m_uSkyProgram, "uHorizonColor", sky.horizonColor);
    gl::Uniform1f(gl::GetUniformLocation(m_uSkyProgram, "uHeight"), sky.flHeight);
    gl::Uniform1f(gl::GetUniformLocation(m_uSkyProgram, "uRepeat"), sky.flRepeat);
    gl::Uniform2f(gl::GetUniformLocation(m_uSkyProgram, "uOffset"), sky.offset.flX, sky.offset.flY);
    gl::Uniform2f(gl::GetUniformLocation(m_uSkyProgram, "uHaze"), sky.flHazeFull, sky.flHazeEnd);
    const bool bTextured = sky.uTexture < m_vecTextures.size();
    gl::Uniform1i(gl::GetUniformLocation(m_uSkyProgram, "uTextured"), bTextured ? 1 : 0);
    if (bTextured)
    {
        gl::BindTextureUnit(0, m_vecTextures[sky.uTexture]);
    }
    gl::BindVertexArray(m_uSkyVertexArray);
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
}

void CSceneRenderer::SetLines(const std::vector<SVector3>& vecPoints)
{
    // The functions are only loaded with a context, which exists if there is a
    // buffer or a program.
    if (m_uLineBuffer != 0)
    {
        gl::DeleteBuffers(1, &m_uLineBuffer);
        m_uLineBuffer = 0;
    }
    m_iLinePointCount = 0;
    if (m_uLineProgram == 0 || vecPoints.empty())
    {
        return;
    }
    gl::CreateBuffers(1, &m_uLineBuffer);
    gl::NamedBufferStorage(m_uLineBuffer, static_cast<GLsizeiptr>(vecPoints.size() * sizeof(SVector3)),
                           vecPoints.data(), 0);
    gl::VertexArrayVertexBuffer(m_uLineVertexArray, VERTEX_BINDING, m_uLineBuffer, 0, sizeof(SVector3));
    m_iLinePointCount = static_cast<GLsizei>(vecPoints.size());
}

void CSceneRenderer::DrawLines(const SMatrix4& viewProjection, const SVector3& color) const
{
    if (m_iLinePointCount == 0)
    {
        return;
    }
    gl::Enable(GL_DEPTH_TEST);
    gl::UseProgram(m_uLineProgram);
    gl::UniformMatrix4fv(gl::GetUniformLocation(m_uLineProgram, "uViewProjection"), 1, GL_FALSE,
                         viewProjection.flValues.data());
    SetVector(m_uLineProgram, "uColor", color);
    gl::BindVertexArray(m_uLineVertexArray);
    gl::DrawArrays(GL_LINES, 0, m_iLinePointCount);
}

} // namespace amber
