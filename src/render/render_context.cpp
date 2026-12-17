/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    render_context.cpp
 * Purpose: The OpenGL context on the window and what the driver tells about
 *          the graphics card, see render_context.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/render_context.hpp"

#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"

#include <array>
#include <string_view>

namespace amber
{

namespace
{

constexpr int KIB_PER_MIB = 1024;

std::string GetGlString(GLenum eName)
{
    const GLubyte* pText = gl::GetString(eName);
    return pText != nullptr ? reinterpret_cast<const char*>(pText) : "unknown";
}

bool HasExtension(std::string_view strName)
{
    GLint iCount = 0;
    gl::GetIntegerv(GL_NUM_EXTENSIONS, &iCount);
    for (GLint i = 0; i < iCount; ++i)
    {
        const GLubyte* pName = gl::GetStringi(GL_EXTENSIONS, static_cast<GLuint>(i));
        if (pName != nullptr && strName == reinterpret_cast<const char*>(pName))
        {
            return true;
        }
    }
    return false;
}

} // namespace

CRenderContext::~CRenderContext()
{
    Destroy();
}

SDL_WindowFlags CRenderContext::PrepareWindow()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, gl::REQUIRED_MAJOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, gl::REQUIRED_MINOR_VERSION);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
#ifndef NDEBUG
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
    return SDL_WINDOW_OPENGL;
}

bool CRenderContext::Create(SDL_Window* pWindow, bool bVSync)
{
    m_pContext = SDL_GL_CreateContext(pWindow);
    if (m_pContext == nullptr)
    {
        LogError("OpenGL {}.{} context creation failed: {}", gl::REQUIRED_MAJOR_VERSION, gl::REQUIRED_MINOR_VERSION,
                 SDL_GetError());
        return false;
    }
    m_pWindow = pWindow;

    if (!gl::Load())
    {
        Destroy();
        return false;
    }
#ifndef NDEBUG
    gl::EnableDebugOutput();
#endif

    SetVSync(bVSync);
    m_gpuInfo = {GetGlString(GL_VENDOR), GetGlString(GL_RENDERER), GetGlString(GL_VERSION),
                 GetGlString(GL_SHADING_LANGUAGE_VERSION), std::nullopt};
    if (HasExtension("GL_NVX_gpu_memory_info"))
    {
        m_eMemoryInfo = EMemoryInfo::NVIDIA;
        GLint iKib = 0;
        gl::GetIntegerv(GL_GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX, &iKib);
        m_gpuInfo.iVideoMemory = iKib / KIB_PER_MIB;
    }
    else if (HasExtension("GL_ATI_meminfo"))
    {
        // Tells only what is free, not the size.
        m_eMemoryInfo = EMemoryInfo::AMD;
    }
    return true;
}

std::optional<int> CRenderContext::QueryFreeVideoMemory() const
{
    if (m_pContext == nullptr)
    {
        return std::nullopt;
    }
    switch (m_eMemoryInfo)
    {
        case EMemoryInfo::NONE:
            break;
        case EMemoryInfo::NVIDIA:
        {
            GLint iKib = 0;
            gl::GetIntegerv(GL_GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX, &iKib);
            return iKib / KIB_PER_MIB;
        }
        case EMemoryInfo::AMD:
        {
            // Free memory of the texture pool, the largest free block, and
            // the same for shared memory.
            std::array<GLint, 4> values{};
            gl::GetIntegerv(GL_TEXTURE_FREE_MEMORY_ATI, values.data());
            return values[0] / KIB_PER_MIB;
        }
    }
    return std::nullopt;
}

void CRenderContext::Destroy()
{
    if (m_pContext != nullptr)
    {
        SDL_GL_DestroyContext(m_pContext);
        m_pContext = nullptr;
    }
    m_pWindow = nullptr;
}

void CRenderContext::Present()
{
    SDL_GL_SwapWindow(m_pWindow);
}

void CRenderContext::SetVSync(bool bVSync)
{
    if (!SDL_GL_SetSwapInterval(bVSync ? 1 : 0))
    {
        LogWarning("Cannot turn V-Sync {}: {}", bVSync ? "on" : "off", SDL_GetError());
        return;
    }
    m_bVSync = bVSync;
}

} // namespace amber
