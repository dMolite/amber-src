/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    gl_name.cpp
 * Purpose: Release functions of the OpenGL objects, see gl_name.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/gl_name.hpp"

#include "render/gl/gl_loader.hpp"

#include <type_traits>

namespace amber
{

static_assert(std::is_same_v<GLuint, std::uint32_t>, "OpenGL names are 32-bit unsigned integers");

void DeleteGlBuffer(std::uint32_t uName)
{
    gl::DeleteBuffers(1, &uName);
}

void DeleteGlVertexArray(std::uint32_t uName)
{
    gl::DeleteVertexArrays(1, &uName);
}

void DeleteGlProgram(std::uint32_t uName)
{
    gl::DeleteProgram(uName);
}

void DeleteGlSampler(std::uint32_t uName)
{
    gl::DeleteSamplers(1, &uName);
}

void DeleteGlTexture(std::uint32_t uName)
{
    gl::DeleteTextures(1, &uName);
}

void DeleteGlFramebuffer(std::uint32_t uName)
{
    gl::DeleteFramebuffers(1, &uName);
}

void DeleteGlRenderbuffer(std::uint32_t uName)
{
    gl::DeleteRenderbuffers(1, &uName);
}

void DeleteGlQuery(std::uint32_t uName)
{
    gl::DeleteQueries(1, &uName);
}

} // namespace amber
