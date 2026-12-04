/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    explorer.cpp
 * Purpose: Window, Dear ImGui and frame loop of the explorer, see explorer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "explorer.hpp"

#include "core/log.hpp"
#include "render/gl/gl_loader.hpp"
#include "theme.hpp"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <utility>

namespace amber::explorer
{

namespace
{

// The shader version of the OpenGL context the window creates.
constexpr const char* GLSL_VERSION = "#version 460 core";
// While minimised the loop only waits for events, at most this long.
constexpr Sint32 MINIMIZED_WAIT_MS = 100;

} // namespace

CExplorer::CExplorer(const CConfig& config, std::string strBaseDirectory)
    : m_config(config), m_strLayoutFile(std::move(strBaseDirectory) + "amber_explorer.ini")
{
}

CExplorer::~CExplorer()
{
    Shutdown();
}

int CExplorer::Run()
{
    if (!Initialize())
    {
        return 1;
    }
    m_bRunning = true;
    while (m_bRunning)
    {
        if (m_window.IsMinimized())
        {
            SDL_WaitEventTimeout(nullptr, MINIMIZED_WAIT_MS);
        }
        ProcessEvents();
        if (m_bRunning && !m_window.IsMinimized())
        {
            DrawFrame();
        }
    }
    return 0;
}

bool CExplorer::Initialize()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        LogError("SDL_Init failed: {}", SDL_GetError());
        return false;
    }
    m_bSdlStarted = true;
    if (!m_window.Create(m_config))
    {
        return false;
    }
    m_window.SetTitle("Amber Explorer");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    m_bImGuiStarted = true;
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    io.IniFilename = m_strLayoutFile.c_str();
    if (!ImGui_ImplSDL3_InitForOpenGL(m_window.GetSdlWindow(), m_window.GetGlContext()) ||
        !ImGui_ImplOpenGL3_Init(GLSL_VERSION))
    {
        LogError("Dear ImGui cannot use the window");
        return false;
    }
    LogInfo("Dear ImGui {}", ImGui::GetVersion());

    const float flScale = SDL_GetWindowDisplayScale(m_window.GetSdlWindow());
    ApplyTheme(flScale > 0.0F ? flScale : 1.0F);
    if (const char* szFont = LoadInterfaceFont())
    {
        LogInfo("Interface font: {}", szFont);
    }
    else
    {
        LogWarning("No interface font found, using the built-in font of Dear ImGui");
    }
    return true;
}

void CExplorer::Shutdown()
{
    if (m_bImGuiStarted)
    {
        // The backends report whether they were started, so this is safe after a
        // failed Initialize as well.
        if (ImGui::GetIO().BackendRendererUserData != nullptr)
        {
            ImGui_ImplOpenGL3_Shutdown();
        }
        if (ImGui::GetIO().BackendPlatformUserData != nullptr)
        {
            ImGui_ImplSDL3_Shutdown();
        }
        ImGui::DestroyContext();
        m_bImGuiStarted = false;
    }
    m_window.Destroy();
    if (m_bSdlStarted)
    {
        SDL_Quit();
        m_bSdlStarted = false;
    }
}

void CExplorer::ProcessEvents()
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        ImGui_ImplSDL3_ProcessEvent(&event);
        if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                                             event.window.windowID == SDL_GetWindowID(m_window.GetSdlWindow())))
        {
            m_bRunning = false;
        }
    }
}

void CExplorer::DrawFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    DrawTestWindow();
    if (m_bShowDemo)
    {
        ImGui::ShowDemoWindow(&m_bShowDemo);
    }

    ImGui::Render();
    int iWidth = 0;
    int iHeight = 0;
    m_window.GetPixelSize(iWidth, iHeight);
    gl::Viewport(0, 0, iWidth, iHeight);
    const ImVec4& background = palette::WOOD_DEEP;
    gl::ClearColor(background.x, background.y, background.z, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    m_window.SwapBuffers();
}

// Shows that the window, OpenGL and Dear ImGui work together. The panels of the
// explorer replace it.
void CExplorer::DrawTestWindow()
{
    ImGui::SetNextWindowPos(ImVec2(40.0F, 40.0F), ImGuiCond_FirstUseEver);
    ImGui::Begin("Render test", nullptr, ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::Text("Amber Explorer");
    ImGui::Separator();
    ImGui::Text("Dear ImGui %s", ImGui::GetVersion());
    ImGui::Text("OpenGL %s", reinterpret_cast<const char*>(gl::GetString(GL_VERSION)));
    ImGui::Text("%.1f frames per second (%.2f ms)", static_cast<double>(ImGui::GetIO().Framerate),
                static_cast<double>(1000.0F / ImGui::GetIO().Framerate));
    ImGui::Checkbox("Show the Dear ImGui demo", &m_bShowDemo);

    // A few elements in the colours of the theme, until the panels show them.
    ImGui::SeparatorText("Theme");
    ImGui::TextColored(palette::AMBER, "Amber");
    ImGui::SameLine();
    ImGui::TextColored(palette::TEXT_MUTED, "muted");
    ImGui::SameLine();
    ImGui::TextColored(palette::RUST_LIGHT, "warning");
    ImGui::Button("Button");
    ImGui::SameLine();
    ImGui::Selectable("Selected entry", true, ImGuiSelectableFlags_None, ImVec2(160.0F, 0.0F));
    if (ImGui::BeginTable("sample", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("ID");
        ImGui::TableSetupColumn("Type");
        ImGui::TableSetupColumn("Name");
        ImGui::TableHeadersRow();
        for (const char* szName : {"SMayanHead-00", "TrnPlacement-00", "Pbarrett50cal-00"})
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("80000002");
            ImGui::TableNextColumn();
            ImGui::TextUnformatted("object");
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(szName);
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

} // namespace amber::explorer
