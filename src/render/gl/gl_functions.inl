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
AMBER_GL_FUNCTION(decltype(&::glDrawArrays), DrawArrays)
AMBER_GL_FUNCTION(decltype(&::glPolygonMode), PolygonMode)
AMBER_GL_FUNCTION(decltype(&::glViewport), Viewport)

// OpenGL 2.0: shaders and uniforms
AMBER_GL_FUNCTION(PFNGLATTACHSHADERPROC, AttachShader)
AMBER_GL_FUNCTION(PFNGLCOMPILESHADERPROC, CompileShader)
AMBER_GL_FUNCTION(PFNGLCREATEPROGRAMPROC, CreateProgram)
AMBER_GL_FUNCTION(PFNGLCREATESHADERPROC, CreateShader)
AMBER_GL_FUNCTION(PFNGLDELETEPROGRAMPROC, DeleteProgram)
AMBER_GL_FUNCTION(PFNGLDELETESHADERPROC, DeleteShader)
AMBER_GL_FUNCTION(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog)
AMBER_GL_FUNCTION(PFNGLGETPROGRAMIVPROC, GetProgramiv)
AMBER_GL_FUNCTION(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog)
AMBER_GL_FUNCTION(PFNGLGETSHADERIVPROC, GetShaderiv)
AMBER_GL_FUNCTION(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation)
AMBER_GL_FUNCTION(PFNGLLINKPROGRAMPROC, LinkProgram)
AMBER_GL_FUNCTION(PFNGLSHADERSOURCEPROC, ShaderSource)
AMBER_GL_FUNCTION(PFNGLUNIFORM3FPROC, Uniform3f)
AMBER_GL_FUNCTION(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv)
AMBER_GL_FUNCTION(PFNGLUSEPROGRAMPROC, UseProgram)

// OpenGL 3.0: vertex arrays
AMBER_GL_FUNCTION(PFNGLBINDVERTEXARRAYPROC, BindVertexArray)
AMBER_GL_FUNCTION(PFNGLDELETEBUFFERSPROC, DeleteBuffers)
AMBER_GL_FUNCTION(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays)

// OpenGL 4.5: direct state access
AMBER_GL_FUNCTION(PFNGLCREATEBUFFERSPROC, CreateBuffers)
AMBER_GL_FUNCTION(PFNGLCREATEVERTEXARRAYSPROC, CreateVertexArrays)
AMBER_GL_FUNCTION(PFNGLENABLEVERTEXARRAYATTRIBPROC, EnableVertexArrayAttrib)
AMBER_GL_FUNCTION(PFNGLNAMEDBUFFERSTORAGEPROC, NamedBufferStorage)
AMBER_GL_FUNCTION(PFNGLVERTEXARRAYATTRIBBINDINGPROC, VertexArrayAttribBinding)
AMBER_GL_FUNCTION(PFNGLVERTEXARRAYATTRIBFORMATPROC, VertexArrayAttribFormat)
AMBER_GL_FUNCTION(PFNGLVERTEXARRAYVERTEXBUFFERPROC, VertexArrayVertexBuffer)

// OpenGL 4.3: debug output
AMBER_GL_FUNCTION(PFNGLDEBUGMESSAGECALLBACKPROC, DebugMessageCallback)
AMBER_GL_FUNCTION(PFNGLDEBUGMESSAGECONTROLPROC, DebugMessageControl)
