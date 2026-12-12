/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    imgui_layer.cpp
 * Purpose: Dear ImGui on the window, see imgui_layer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/imgui_layer.hpp"

#include "core/log.hpp"
#include "platform/window.hpp"
#include "ui/theme.hpp"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

namespace amber::ui
{

namespace
{

// The shader version of the OpenGL context the window creates.
constexpr const char* GLSL_VERSION = "#version 460 core";

} // namespace

CImGuiLayer::~CImGuiLayer()
{
    Stop();
}

bool CImGuiLayer::Start(const CWindow& window, const char* szIniFile, bool bDocking)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    m_bStarted = true;
    ImGuiIO& io = ImGui::GetIO();
    if (bDocking)
    {
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    }
    io.IniFilename = szIniFile;
    if (!ImGui_ImplSDL3_InitForOpenGL(window.GetSdlWindow(), window.GetGlContext()) ||
        !ImGui_ImplOpenGL3_Init(GLSL_VERSION))
    {
        LogError("Dear ImGui cannot use the window");
        return false;
    }
    LogInfo("Dear ImGui {}", ImGui::GetVersion());

    const float flScale = SDL_GetWindowDisplayScale(window.GetSdlWindow());
    ApplyTheme(flScale > 0.0F ? flScale : 1.0F);
    LogDebug("Display scale {:.2f}", flScale);
    if (const SFont font = LoadInterfaceFont(); font.pFont != nullptr)
    {
        LogInfo("Interface font: {}", font.szPath);
    }
    else
    {
        // Added first, so that it stays the default before other fonts.
        io.Fonts->AddFontDefault();
        LogWarning("No interface font found, using the built-in font of Dear ImGui");
    }
    return true;
}

void CImGuiLayer::Stop()
{
    if (!m_bStarted)
    {
        return;
    }
    // The backends report whether they were started, so this is safe after a
    // failed Start as well.
    if (ImGui::GetIO().BackendRendererUserData != nullptr)
    {
        ImGui_ImplOpenGL3_Shutdown();
    }
    if (ImGui::GetIO().BackendPlatformUserData != nullptr)
    {
        ImGui_ImplSDL3_Shutdown();
    }
    ImGui::DestroyContext();
    m_bStarted = false;
}

void CImGuiLayer::ProcessEvent(const SDL_Event& event) const
{
    if (m_bStarted)
    {
        ImGui_ImplSDL3_ProcessEvent(&event);
    }
}

void CImGuiLayer::BeginFrame() const
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void CImGuiLayer::EndFrame() const
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

} // namespace amber::ui
