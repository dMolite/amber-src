/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture.hpp
 * Purpose: OpenGL textures from RGBA texels, from a PNG file with the loader
 *          of SDL, or empty to draw into; and samplers, which read a texture
 *          in another way than its own. Need the current OpenGL context.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/gl_name.hpp"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace amber
{

// How a texture looks when it is drawn larger than it is: smooth for models,
// sharp to see the single texels.
enum class ETextureFilter
{
    SMOOTH,
    SHARP,
};

// What lies beyond the edge of a texture: the texture again, or its edge.
enum class ETextureWrap
{
    REPEAT,
    CLAMP,
};

// Owns one texture; deletes it with Reset or when destroyed, so it must not
// outlive the OpenGL context.
class CTexture
{
public:
    CTexture() = default;
    ~CTexture() = default;

    CTexture(const CTexture&) = delete;
    CTexture& operator=(const CTexture&) = delete;
    CTexture(CTexture&& other) noexcept;
    CTexture& operator=(CTexture&& other) noexcept;

    // Replaces the texture by the picture of a PNG file. Returns false and a
    // reason in strError; the texture is then empty.
    bool LoadPng(const std::filesystem::path& path, std::string& strError);

    // Replaces the texture by one with all mipmap levels from four bytes per
    // texel (red, green, blue, alpha), rows from top to bottom. It repeats
    // beyond its edges. szName labels it for debuggers.
    void Create(std::uint32_t uWidth, std::uint32_t uHeight, std::span<const std::uint8_t> texels,
                ETextureFilter eFilter = ETextureFilter::SMOOTH, const char* szName = nullptr);

    // Replaces the texture by an empty one of one level to draw into, smooth
    // and clamped at its edges, as the picture of a framebuffer.
    void CreateTarget(int iWidth, int iHeight, const char* szName);

    // Replaces the texture by an array of iLayers empty square pictures of
    // iSize pixels with all mipmap levels, to draw into one by one. Smooth,
    // sharp also where it is seen at a flat angle, and clamped at its edges.
    void CreateLayers(int iSize, int iLayers, const char* szName);

    // Replaces the texture by a view of the layer iLayer of layers, which
    // CreateLayers made: it shares its texels, so that the mipmap levels of
    // this layer alone can be computed. layers has to outlive it.
    void CreateLayerView(const CTexture& layers, int iLayer, const char* szName);

    // Replaces the texture by one of two unsigned 16 bit numbers per texel,
    // uWidth x uHeight texels, rows from bottom to top. Shaders read it
    // exactly, with texelFetch.
    void CreateNumberPairs(std::uint32_t uWidth, std::uint32_t uHeight, std::span<const std::uint16_t> values,
                           const char* szName);

    // Replaces all numbers of a texture made by CreateNumberPairs; values has
    // the size it was made with.
    void UpdateNumberPairs(std::span<const std::uint16_t> values) const;

    // Computes the mipmap levels again from the first one, after drawing into
    // it.
    void UpdateMipmaps() const;

    void Reset();

    // 0 while empty.
    std::uint32_t GetId() const
    {
        return m_name.Get();
    }

    bool IsEmpty() const
    {
        return m_name.Get() == 0;
    }

    std::uint32_t GetWidth() const
    {
        return m_uWidth;
    }

    std::uint32_t GetHeight() const
    {
        return m_uHeight;
    }

    // Makes the texture the one the shaders read at uUnit.
    void Bind(std::uint32_t uUnit) const;

private:
    CGlName<&DeleteGlTexture> m_name;
    std::uint32_t m_uWidth = 0;
    std::uint32_t m_uHeight = 0;
};

// Reads textures bound to a unit with its own filter and edges instead of
// theirs. Can be moved, not copied.
class CSampler
{
public:
    // Replaces the sampler. Smaller than the texture, it always blends the
    // mipmap levels. szName labels it for debuggers.
    void Create(ETextureFilter eFilter, ETextureWrap eWrap, const char* szName);

    void Reset()
    {
        m_name.Reset();
    }

    bool IsEmpty() const
    {
        return m_name.Get() == 0;
    }

    // Reads the texture at uUnit through this sampler.
    void Bind(std::uint32_t uUnit) const;
    // Reads the texture at uUnit in its own way again.
    static void Release(std::uint32_t uUnit);

private:
    CGlName<&DeleteGlSampler> m_name;
};

} // namespace amber
