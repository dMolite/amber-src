/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_renderer.cpp
 * Purpose: Shaders and drawing of the scene renderer, see scene_renderer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/scene_renderer.hpp"

#include "render/gl/gl_loader.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace amber
{

namespace
{

// The matrix of an instance takes the locations 3 to 6.
constexpr const char* VERTEX_SHADER = R"(layout(location = 0) in vec3 aPosition;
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

constexpr const char* FRAGMENT_SHADER = R"(in vec3 vPosition;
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
constexpr const char* SKY_VERTEX_SHADER = R"(uniform vec3 uForward;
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

constexpr const char* SKY_FRAGMENT_SHADER = R"(in vec3 vRay;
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

constexpr const char* LINE_VERTEX_SHADER = R"(layout(location = 0) in vec3 aPosition;
uniform mat4 uViewProjection;
void main()
{
    gl_Position = uViewProjection * vec4(aPosition, 1.0);
}
)";

constexpr const char* LINE_FRAGMENT_SHADER = R"(uniform vec3 uColor;
out vec4 fragmentColor;
void main()
{
    fragmentColor = vec4(uColor, 1.0);
}
)";

constexpr SVector3 AMBER = {0.95F, 0.68F, 0.28F};

constexpr std::uint32_t VERTEX_BINDING = 0;
constexpr std::uint32_t INSTANCE_BINDING = 1;
constexpr std::uint32_t FIRST_MATRIX_LOCATION = 3;

// Brings overlays in front of what they lie on, by a few steps of the depth
// buffer and so at every distance.
constexpr float OVERLAY_OFFSET_SLOPE = -1.0F;
constexpr float OVERLAY_OFFSET_STEPS = -4.0F;

template <typename TElement> std::span<const std::byte> AsBytes(const std::vector<TElement>& vecElements)
{
    return std::as_bytes(std::span(vecElements));
}

} // namespace

CSceneRenderer::~CSceneRenderer()
{
    Clear();
}

bool CSceneRenderer::Create()
{
    if (!m_program.Create("scene", VERTEX_SHADER, FRAGMENT_SHADER) ||
        !m_skyProgram.Create("scene sky", SKY_VERTEX_SHADER, SKY_FRAGMENT_SHADER) ||
        !m_lineProgram.Create("scene lines", LINE_VERTEX_SHADER, LINE_FRAGMENT_SHADER))
    {
        m_program.Reset();
        m_skyProgram.Reset();
        return false;
    }
    // The same filtering as the textures themselves.
    m_clampSampler.Create(ETextureFilter::SMOOTH, ETextureWrap::CLAMP, "scene clamp");

    m_skyVertexArray.Create("scene sky");
    m_lineVertexArray.Create("scene lines");
    m_lineVertexArray.AddAttribute(0, 3, 0, VERTEX_BINDING);

    m_iViewProjectionLocation = m_program.GetLocation("uViewProjection");
    m_iLightLocation = m_program.GetLocation("uLightDirection");
    m_iColorLocation = m_program.GetLocation("uColor");
    m_iFlatLocation = m_program.GetLocation("uFlat");
    m_iTexturedLocation = m_program.GetLocation("uTextured");
    m_iFogColorLocation = m_program.GetLocation("uFogColor");
    m_iFogHalfLocation = m_program.GetLocation("uFogHalf");
    m_iEyeLocation = m_program.GetLocation("uEye");
    m_iReliefLocation = m_program.GetLocation("uRelief");
    m_iBlendedLocation = m_program.GetLocation("uBlended");
    m_iOpacityLocation = m_program.GetLocation("uOpacity");
    return true;
}

void CSceneRenderer::Clear()
{
    // Deleting the vertex array that is bound while the program is in use
    // makes the driver build the shader again for the empty state. Released
    // first, nothing is in use.
    if (IsCreated())
    {
        CShaderProgram::Release();
        CVertexArray::Release();
    }
    m_vecModels.clear();
    SetLines({});
    m_vecTextures.clear();
    m_vecNormalTextures.clear();
    m_vecBlendedTextures.clear();
}

std::size_t CSceneRenderer::AddTexture(const formats::SImage& image)
{
    CTexture& texture = m_vecTextures.emplace_back();
    texture.Create(image.uWidth, image.uHeight, image.vecRgba, ETextureFilter::SMOOTH, "scene texture");
    CTexture& normals = m_vecNormalTextures.emplace_back();
    if (!image.vecNormals.empty())
    {
        normals.Create(image.uWidth, image.uHeight, image.vecNormals, ETextureFilter::SMOOTH, "scene relief");
    }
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

        model.vertices.Create(AsBytes(mesh.vecVertices), "scene vertices");
        CVertexArray& array = model.vertexArray;
        array.Create("scene model");
        array.SetBuffer(VERTEX_BINDING, model.vertices, sizeof(SMeshVertex));
        array.AddAttribute(0, 3, offsetof(SMeshVertex, position), VERTEX_BINDING);
        array.AddAttribute(1, 3, offsetof(SMeshVertex, normal), VERTEX_BINDING);
        array.AddAttribute(2, 2, offsetof(SMeshVertex, textureCoordinate), VERTEX_BINDING);
        // One attribute per column of the matrix, advancing once per instance.
        for (std::uint32_t uColumn = 0; uColumn < 4; ++uColumn)
        {
            array.AddAttribute(FIRST_MATRIX_LOCATION + uColumn, 4, std::size_t{uColumn} * 4 * sizeof(float),
                               INSTANCE_BINDING);
        }
        array.SetPerInstance(INSTANCE_BINDING);
    }
    m_vecModels.push_back(std::move(model));
    return m_vecModels.size() - 1;
}

void CSceneRenderer::SetInstances(std::size_t uModel, const std::vector<SMatrix4>& vecTransforms)
{
    if (uModel >= m_vecModels.size() || m_vecModels[uModel].vertexArray.IsEmpty())
    {
        return;
    }
    SModel& model = m_vecModels[uModel];
    model.iInstanceCount = static_cast<int>(vecTransforms.size());
    if (vecTransforms.empty())
    {
        return;
    }
    model.instances.Write(AsBytes(vecTransforms), "scene instances");
    // The buffer may have a new number.
    model.vertexArray.SetBuffer(INSTANCE_BINDING, model.instances, sizeof(SMatrix4));
}

void CSceneRenderer::Draw(const SMatrix4& viewProjection, const SVector3& lightDirection, ERenderStyle eStyle,
                          bool bWireframe, const SFog& fog, bool bRelief) const
{
    gl::Enable(GL_DEPTH_TEST);
    gl::PolygonMode(GL_FRONT_AND_BACK, bWireframe ? GL_LINE : GL_FILL);
    m_program.Use();
    m_program.Set(m_iViewProjectionLocation, viewProjection);
    m_program.Set(m_iLightLocation, lightDirection);
    const bool bFlat = eStyle == ERenderStyle::FLAT;
    m_program.Set(m_iFlatLocation, bFlat);
    m_program.Set(m_iFogColorLocation, fog.color);
    m_program.Set(m_iFogHalfLocation, fog.flHalfDistance);
    m_program.Set(m_iEyeLocation, fog.eye);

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
    CSampler::Release(0);
    CSampler::Release(1);
    // Clearing the depth buffer needs this again.
    gl::DepthMask(GL_TRUE);
}

void CSceneRenderer::DrawModel(const SModel& model, bool bFlat, bool bRelief, bool bBlended) const
{
    if (model.iInstanceCount == 0)
    {
        return;
    }
    model.vertexArray.Bind();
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
        m_program.Set(m_iColorLocation, bFlat ? AMBER : surface.color);
        m_program.Set(m_iTexturedLocation, bTextured);
        m_program.Set(m_iBlendedLocation, bBlended);
        m_program.Set(m_iOpacityLocation, bTextured ? 1.0F : surface.flOpacity);
        if (bTextured)
        {
            m_vecTextures[surface.uTexture].Bind(0);
        }
        if (model.vecClamped[i])
        {
            m_clampSampler.Bind(0);
            m_clampSampler.Bind(1);
        }
        else
        {
            CSampler::Release(0);
            CSampler::Release(1);
        }
        const bool bShowRelief = bRelief && bTextured && !m_vecNormalTextures[surface.uTexture].IsEmpty();
        m_program.Set(m_iReliefLocation, bShowRelief);
        if (bShowRelief)
        {
            m_vecNormalTextures[surface.uTexture].Bind(1);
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
    m_skyProgram.Use();
    m_skyProgram.Set("uForward", sky.forward);
    m_skyProgram.Set("uRight", sky.right);
    m_skyProgram.Set("uUp", sky.up);
    m_skyProgram.Set("uHorizonColor", sky.horizonColor);
    m_skyProgram.Set("uHeight", sky.flHeight);
    m_skyProgram.Set("uRepeat", sky.flRepeat);
    m_skyProgram.Set("uOffset", sky.offset);
    m_skyProgram.Set("uHaze", SVector2{sky.flHazeFull, sky.flHazeEnd});
    const bool bTextured = sky.uTexture < m_vecTextures.size();
    m_skyProgram.Set("uTextured", bTextured);
    if (bTextured)
    {
        m_vecTextures[sky.uTexture].Bind(0);
    }
    m_skyVertexArray.Bind();
    gl::DrawArrays(GL_TRIANGLES, 0, 3);
}

void CSceneRenderer::SetLines(const std::vector<SVector3>& vecPoints)
{
    m_iLinePointCount = static_cast<int>(vecPoints.size());
    // Without the program there is no context either.
    if (!m_lineProgram.IsEmpty() && !vecPoints.empty())
    {
        m_lineBuffer.Write(AsBytes(vecPoints), "scene lines");
        // The buffer may have a new number.
        m_lineVertexArray.SetBuffer(VERTEX_BINDING, m_lineBuffer, sizeof(SVector3));
    }
    else
    {
        m_lineBuffer.Reset();
        m_iLinePointCount = 0;
    }
}

void CSceneRenderer::DrawLines(const SMatrix4& viewProjection, const SVector3& color) const
{
    if (m_iLinePointCount == 0)
    {
        return;
    }
    gl::Enable(GL_DEPTH_TEST);
    m_lineProgram.Use();
    m_lineProgram.Set("uViewProjection", viewProjection);
    m_lineProgram.Set("uColor", color);
    m_lineVertexArray.Bind();
    gl::DrawArrays(GL_LINES, 0, m_iLinePointCount);
}

} // namespace amber
