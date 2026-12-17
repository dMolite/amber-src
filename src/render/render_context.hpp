/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    render_context.hpp
 * Purpose: The OpenGL context on the window: creates it, loads the functions,
 *          switches debug output and V-Sync and shows the finished picture.
 *          Releases the context automatically.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <SDL3/SDL_video.h>

#include <optional>
#include <string>

namespace amber
{

// What the driver tells about the graphics card, for reports of problems.
struct SGpuInfo
{
    std::string strVendor;
    std::string strRenderer;
    // The OpenGL version; its end names the version of the driver.
    std::string strVersion;
    std::string strShadingLanguage;
    // Dedicated video memory in MiB; empty if the driver does not tell.
    std::optional<int> iVideoMemory;
};

class CRenderContext
{
public:
    CRenderContext() = default;
    // Calls Destroy.
    ~CRenderContext();

    CRenderContext(const CRenderContext&) = delete;
    CRenderContext& operator=(const CRenderContext&) = delete;
    CRenderContext(CRenderContext&&) = delete;
    CRenderContext& operator=(CRenderContext&&) = delete;

    // Asks SDL for the context the renderer needs and returns the flags the
    // window must be created with. Call it before the window is created.
    static SDL_WindowFlags PrepareWindow();

    // Creates the context on pWindow, which must outlive it. Returns false and
    // logs the reason.
    bool Create(SDL_Window* pWindow, bool bVSync);

    // Safe to call repeatedly. Everything that holds OpenGL objects must be
    // released before.
    void Destroy();

    // Shows the finished picture in the window.
    void Present();

    // With V-Sync Present waits for the screen to show the picture. Logs a
    // warning if the driver refuses; IsVSync stays as it was then.
    void SetVSync(bool bVSync);

    bool IsVSync() const
    {
        return m_bVSync;
    }

    // Filled by Create.
    const SGpuInfo& GetGpuInfo() const
    {
        return m_gpuInfo;
    }

    // Free video memory in MiB now; empty if the driver does not tell or
    // there is no context.
    std::optional<int> QueryFreeVideoMemory() const;

private:
    // Extensions that tell the free video memory.
    enum class EMemoryInfo
    {
        NONE,
        NVIDIA,
        AMD,
    };

    SDL_Window* m_pWindow = nullptr;
    SDL_GLContext m_pContext = nullptr;
    SGpuInfo m_gpuInfo;
    EMemoryInfo m_eMemoryInfo = EMemoryInfo::NONE;
    bool m_bVSync = false;
};

} // namespace amber
