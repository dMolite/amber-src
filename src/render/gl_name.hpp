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

#include "core/object_name.hpp"

#include <cstdint>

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

// Owns one name, so it must not outlive the OpenGL context.
template <void (*pDelete)(std::uint32_t)> using CGlName = CObjectName<pDelete>;

} // namespace amber
