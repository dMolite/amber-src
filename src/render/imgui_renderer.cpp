/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    imgui_renderer.cpp
 * Purpose: The drawing side of Dear ImGui, see imgui_renderer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/imgui_renderer.hpp"

#include "core/log.hpp"
#include "render/framebuffer.hpp"
#include "render/gl/gl_loader.hpp"
#include "render/texture.hpp"

#include <imgui_impl_opengl3.h>

namespace amber
{

bool StartImGuiRenderer()
{
    if (!ImGui_ImplOpenGL3_Init(gl::SHADER_VERSION))
    {
        LogError("Dear ImGui cannot draw with OpenGL");
        return false;
    }
    return true;
}

void StopImGuiRenderer()
{
    // The backend reports whether it was started.
    if (ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().BackendRendererUserData != nullptr)
    {
        ImGui_ImplOpenGL3_Shutdown();
    }
}

void BeginImGuiRendererFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
}

void DrawImGuiFrame()
{
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

ImTextureID ToImGuiTexture(const CTexture& texture)
{
    return static_cast<ImTextureID>(texture.GetId());
}

ImTextureID ToImGuiTexture(const CFramebuffer& framebuffer)
{
    return static_cast<ImTextureID>(framebuffer.GetColorTexture());
}

} // namespace amber
