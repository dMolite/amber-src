/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    gl_name.hpp
 * Purpose: Ownership of the name of one OpenGL object, shared by the building
 *          blocks of the renderer (buffer, vertex array, shader program,
 *          sampler, texture, framebuffer). Free of OpenGL types.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <utility>

namespace amber
{

// Release functions for CGlName, one for each kind of object.
void DeleteGlBuffer(std::uint32_t uName);
void DeleteGlVertexArray(std::uint32_t uName);
void DeleteGlProgram(std::uint32_t uName);
void DeleteGlSampler(std::uint32_t uName);
void DeleteGlTexture(std::uint32_t uName);
void DeleteGlFramebuffer(std::uint32_t uName);
void DeleteGlRenderbuffer(std::uint32_t uName);
void DeleteGlQuery(std::uint32_t uName);

// Owns one name and releases it with pDelete when it is reset or destroyed,
// so it must not outlive the OpenGL context. Can be moved, not copied.
template <void (*pDelete)(std::uint32_t)> class CGlName
{
public:
    CGlName() = default;

    explicit CGlName(std::uint32_t uName) : m_uName(uName)
    {
    }

    ~CGlName()
    {
        Reset();
    }

    CGlName(const CGlName&) = delete;
    CGlName& operator=(const CGlName&) = delete;

    CGlName(CGlName&& other) noexcept : m_uName(std::exchange(other.m_uName, 0))
    {
    }

    CGlName& operator=(CGlName&& other) noexcept
    {
        if (this != &other)
        {
            Reset();
            m_uName = std::exchange(other.m_uName, 0);
        }
        return *this;
    }

    // Releasing 0 is skipped, as the functions only exist with a context.
    void Reset()
    {
        if (m_uName != 0)
        {
            pDelete(m_uName);
            m_uName = 0;
        }
    }

    // 0 while empty.
    std::uint32_t Get() const
    {
        return m_uName;
    }

private:
    std::uint32_t m_uName = 0;
};

} // namespace amber
