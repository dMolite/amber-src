/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    gl_loader.hpp
 * Purpose: Own OpenGL function loader. Function pointers are fetched from the
 *          driver through SDL and exposed as gl::Clear instead of glClear.
 *          Constants and types come from the Khronos headers shipped with SDL.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <SDL3/SDL_opengl.h>

namespace amber::gl
{

// The pointers are called like functions, so they are named like functions.
// NOLINTBEGIN(readability-identifier-naming)
#define AMBER_GL_FUNCTION(TType, Name) extern TType Name;
#include "render/gl/gl_functions.inl"
#undef AMBER_GL_FUNCTION
// NOLINTEND(readability-identifier-naming)

constexpr int REQUIRED_MAJOR_VERSION = 4;
constexpr int REQUIRED_MINOR_VERSION = 6;
// First line of every shader, for the version above.
constexpr const char* SHADER_VERSION = "#version 460 core";

// Loads all functions for the current OpenGL context and checks its version.
// Returns false and logs every missing function if something is unavailable.
bool Load();

// Names an object for debuggers and the debug output; nullptr leaves it
// unnamed.
void Label(GLenum eKind, GLuint uName, const char* szName);

// Routes driver messages into the log. Call after Load. The driver reports the
// most when the context was created with the debug flag.
void EnableDebugOutput();

} // namespace amber::gl
