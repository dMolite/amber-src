/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    gl_functions.inl
 * Purpose: The single list of OpenGL functions the engine uses. To add one,
 *          add one line: AMBER_GL_FUNCTION(<pointer type>, <name without gl>).
 *          The includer defines the macro.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

// OpenGL 1.0 / 1.1: the headers have prototypes but no pointer types for these.
AMBER_GL_FUNCTION(decltype(&::glClear), Clear)
AMBER_GL_FUNCTION(decltype(&::glClearColor), ClearColor)
AMBER_GL_FUNCTION(decltype(&::glEnable), Enable)
AMBER_GL_FUNCTION(decltype(&::glGetIntegerv), GetIntegerv)
AMBER_GL_FUNCTION(decltype(&::glGetString), GetString)

// OpenGL 4.3: debug output
AMBER_GL_FUNCTION(PFNGLDEBUGMESSAGECALLBACKPROC, DebugMessageCallback)
AMBER_GL_FUNCTION(PFNGLDEBUGMESSAGECONTROLPROC, DebugMessageControl)
