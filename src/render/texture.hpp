/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture.hpp
 * Purpose: OpenGL textures from RGBA texels, and a texture that loads itself
 *          from a PNG file with the loader of SDL, for pictures of the
 *          interface. Needs the current OpenGL context.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/gl/gl_loader.hpp"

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

// Creates a texture with all mipmap levels from four bytes per texel (red,
// green, blue, alpha), rows from top to bottom. The caller deletes it.
GLuint CreateTexture(std::uint32_t uWidth, std::uint32_t uHeight, std::span<const std::uint8_t> texels,
                     ETextureFilter eFilter = ETextureFilter::SMOOTH);

// Owns one texture; deletes it with Reset or when destroyed, so it must not
// outlive the OpenGL context.
class CTexture
{
public:
    CTexture() = default;
    ~CTexture();

    CTexture(const CTexture&) = delete;
    CTexture& operator=(const CTexture&) = delete;
    CTexture(CTexture&& other) noexcept;
    CTexture& operator=(CTexture&& other) noexcept;

    // Replaces the texture by the picture of a PNG file. Returns false and a
    // reason in strError; the texture is then empty.
    bool LoadPng(const std::filesystem::path& path, std::string& strError);

    // Replaces the texture by texels as for CreateTexture; texels must hold
    // four bytes for each of them.
    void Create(std::uint32_t uWidth, std::uint32_t uHeight, std::span<const std::uint8_t> texels,
                ETextureFilter eFilter = ETextureFilter::SMOOTH);

    void Reset();

    // 0 while empty.
    GLuint GetId() const
    {
        return m_uId;
    }

    bool IsEmpty() const
    {
        return m_uId == 0;
    }

    std::uint32_t GetWidth() const
    {
        return m_uWidth;
    }

    std::uint32_t GetHeight() const
    {
        return m_uHeight;
    }

private:
    GLuint m_uId = 0;
    std::uint32_t m_uWidth = 0;
    std::uint32_t m_uHeight = 0;
};

} // namespace amber
