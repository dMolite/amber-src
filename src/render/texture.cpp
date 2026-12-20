/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture.cpp
 * Purpose: OpenGL textures and samplers, see texture.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/texture.hpp"

#include "render/gl/gl_loader.hpp"
#include "toolkit/files.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_surface.h>

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>
#include <vector>

namespace amber
{

namespace
{

constexpr std::size_t BYTES_PER_TEXEL = 4;
// Samples along the direction in which a texture seen at a flat angle shrinks
// most; more cost time and show little more.
constexpr GLint MAX_ANISOTROPY = 8;

GLint MagnificationFilter(ETextureFilter eFilter)
{
    return eFilter == ETextureFilter::SHARP ? GL_NEAREST : GL_LINEAR;
}

} // namespace

CTexture::CTexture(CTexture&& other) noexcept
    : m_name(std::move(other.m_name)), m_uWidth(std::exchange(other.m_uWidth, 0)),
      m_uHeight(std::exchange(other.m_uHeight, 0))
{
}

CTexture& CTexture::operator=(CTexture&& other) noexcept
{
    if (this != &other)
    {
        m_name = std::move(other.m_name);
        m_uWidth = std::exchange(other.m_uWidth, 0);
        m_uHeight = std::exchange(other.m_uHeight, 0);
    }
    return *this;
}

bool CTexture::LoadPng(const std::filesystem::path& path, std::string& strError)
{
    Reset();
    SDL_Surface* pLoaded = SDL_LoadPNG(toolkit::PathToUtf8(path).c_str());
    if (pLoaded == nullptr)
    {
        strError = SDL_GetError();
        return false;
    }
    // Palette, RGB or RGBA in the file: the texture always gets RGBA bytes.
    SDL_Surface* pRgba = SDL_ConvertSurface(pLoaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(pLoaded);
    if (pRgba == nullptr)
    {
        strError = SDL_GetError();
        return false;
    }

    // Rows of the surface may be longer than the picture.
    const auto uWidth = static_cast<std::uint32_t>(pRgba->w);
    const auto uHeight = static_cast<std::uint32_t>(pRgba->h);
    const std::size_t uRowSize = std::size_t{uWidth} * BYTES_PER_TEXEL;
    std::vector<std::uint8_t> vecTexels(uRowSize * uHeight);
    const auto* pPixels = static_cast<const std::uint8_t*>(pRgba->pixels);
    for (std::uint32_t uRow = 0; uRow < uHeight; ++uRow)
    {
        std::memcpy(vecTexels.data() + (uRow * uRowSize), pPixels + (std::size_t{uRow} * pRgba->pitch), uRowSize);
    }
    SDL_DestroySurface(pRgba);

    if (uWidth == 0 || uHeight == 0)
    {
        strError = "the picture is empty";
        return false;
    }
    Create(uWidth, uHeight, vecTexels, ETextureFilter::SMOOTH, toolkit::PathToUtf8(path.filename()).c_str());
    return true;
}

void CTexture::Create(std::uint32_t uWidth, std::uint32_t uHeight, std::span<const std::uint8_t> texels,
                      ETextureFilter eFilter, const char* szName)
{
    Reset();
    const auto iWidth = static_cast<GLsizei>(uWidth);
    const auto iHeight = static_cast<GLsizei>(uHeight);
    // Down to the level with 1 x 1 texel.
    const auto iLevels = static_cast<GLsizei>(std::bit_width(std::max(uWidth, uHeight)));

    GLuint uTexture = 0;
    gl::CreateTextures(GL_TEXTURE_2D, 1, &uTexture);
    gl::TextureStorage2D(uTexture, iLevels, GL_RGBA8, iWidth, iHeight);
    gl::TextureSubImage2D(uTexture, 0, 0, 0, iWidth, iHeight, GL_RGBA, GL_UNSIGNED_BYTE, texels.data());
    gl::GenerateTextureMipmap(uTexture);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MAG_FILTER, MagnificationFilter(eFilter));
    gl::Label(GL_TEXTURE, uTexture, szName);
    m_name = CGlName<&DeleteGlTexture>(uTexture);
    m_uWidth = uWidth;
    m_uHeight = uHeight;
}

void CTexture::CreateTarget(int iWidth, int iHeight, const char* szName)
{
    Reset();
    // One level only: the picture is shown at its own size.
    GLuint uTexture = 0;
    gl::CreateTextures(GL_TEXTURE_2D, 1, &uTexture);
    gl::TextureStorage2D(uTexture, 1, GL_RGBA8, iWidth, iHeight);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TextureParameteri(uTexture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TextureParameteri(uTexture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl::Label(GL_TEXTURE, uTexture, szName);
    m_name = CGlName<&DeleteGlTexture>(uTexture);
    m_uWidth = static_cast<std::uint32_t>(iWidth);
    m_uHeight = static_cast<std::uint32_t>(iHeight);
}

void CTexture::CreateLayers(int iSize, int iLayers, const char* szName)
{
    Reset();
    const auto iLevels = static_cast<GLsizei>(std::bit_width(static_cast<std::uint32_t>(iSize)));
    GLuint uTexture = 0;
    gl::CreateTextures(GL_TEXTURE_2D_ARRAY, 1, &uTexture);
    gl::TextureStorage3D(uTexture, iLevels, GL_RGBA8, iSize, iSize, iLayers);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl::TextureParameteri(uTexture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl::TextureParameteri(uTexture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // Every driver of OpenGL 4.5 offers it, as an extension at least.
    GLint iAnisotropy = 1;
    gl::GetIntegerv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &iAnisotropy);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MAX_ANISOTROPY, std::clamp(iAnisotropy, 1, MAX_ANISOTROPY));
    gl::Label(GL_TEXTURE, uTexture, szName);
    m_name = CGlName<&DeleteGlTexture>(uTexture);
    m_uWidth = static_cast<std::uint32_t>(iSize);
    m_uHeight = static_cast<std::uint32_t>(iSize);
}

void CTexture::CreateLayerView(const CTexture& layers, int iLayer, const char* szName)
{
    Reset();
    const auto uLevels = static_cast<GLuint>(std::bit_width(layers.m_uWidth));
    // A view needs a name that no texture used yet.
    GLuint uTexture = 0;
    gl::GenTextures(1, &uTexture);
    gl::TextureView(uTexture, GL_TEXTURE_2D, layers.GetId(), GL_RGBA8, 0, uLevels, static_cast<GLuint>(iLayer), 1);
    gl::Label(GL_TEXTURE, uTexture, szName);
    m_name = CGlName<&DeleteGlTexture>(uTexture);
    m_uWidth = layers.m_uWidth;
    m_uHeight = layers.m_uHeight;
}

void CTexture::CreateNumberPairs(std::uint32_t uWidth, std::uint32_t uHeight, std::span<const std::uint16_t> values,
                                 const char* szName)
{
    Reset();
    const auto iWidth = static_cast<GLsizei>(uWidth);
    const auto iHeight = static_cast<GLsizei>(uHeight);
    GLuint uTexture = 0;
    gl::CreateTextures(GL_TEXTURE_2D, 1, &uTexture);
    gl::TextureStorage2D(uTexture, 1, GL_RG16UI, iWidth, iHeight);
    gl::TextureSubImage2D(uTexture, 0, 0, 0, iWidth, iHeight, GL_RG_INTEGER, GL_UNSIGNED_SHORT, values.data());
    // Numbers cannot be blended.
    gl::TextureParameteri(uTexture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl::TextureParameteri(uTexture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl::Label(GL_TEXTURE, uTexture, szName);
    m_name = CGlName<&DeleteGlTexture>(uTexture);
    m_uWidth = uWidth;
    m_uHeight = uHeight;
}

void CTexture::UpdateNumberPairs(std::span<const std::uint16_t> values) const
{
    gl::TextureSubImage2D(m_name.Get(), 0, 0, 0, static_cast<GLsizei>(m_uWidth), static_cast<GLsizei>(m_uHeight),
                          GL_RG_INTEGER, GL_UNSIGNED_SHORT, values.data());
}

void CTexture::UpdateMipmaps() const
{
    gl::GenerateTextureMipmap(m_name.Get());
}

void CTexture::Reset()
{
    m_name.Reset();
    m_uWidth = 0;
    m_uHeight = 0;
}

void CTexture::Bind(std::uint32_t uUnit) const
{
    gl::BindTextureUnit(uUnit, m_name.Get());
}

void CSampler::Create(ETextureFilter eFilter, ETextureWrap eWrap, const char* szName)
{
    GLuint uSampler = 0;
    gl::CreateSamplers(1, &uSampler);
    const GLint iWrap = eWrap == ETextureWrap::CLAMP ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    gl::SamplerParameteri(uSampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gl::SamplerParameteri(uSampler, GL_TEXTURE_MAG_FILTER, MagnificationFilter(eFilter));
    gl::SamplerParameteri(uSampler, GL_TEXTURE_WRAP_S, iWrap);
    gl::SamplerParameteri(uSampler, GL_TEXTURE_WRAP_T, iWrap);
    gl::Label(GL_SAMPLER, uSampler, szName);
    m_name = CGlName<&DeleteGlSampler>(uSampler);
}

void CSampler::Bind(std::uint32_t uUnit) const
{
    gl::BindSampler(uUnit, m_name.Get());
}

void CSampler::Release(std::uint32_t uUnit)
{
    gl::BindSampler(uUnit, 0);
}

} // namespace amber
