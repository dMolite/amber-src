/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    menu.cpp
 * Purpose: Main menu of the explorer, see menu.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "menu.hpp"

#include "help_windows.hpp"
#include "toolkit/files.hpp"

#include <imgui.h>

namespace amber::explorer
{

namespace
{

// The name of the file, the whole path is shown as tooltip.
void DrawRecentFiles(const SMenuState& state, SMenuRequest& request)
{
    const bool bAny = state.pRecentFiles != nullptr && !state.pRecentFiles->empty();
    if (!ImGui::BeginMenu("Open Recent", bAny))
    {
        return;
    }
    int iIndex = 0;
    for (const std::string& strPath : *state.pRecentFiles)
    {
        ImGui::PushID(iIndex++);
        const std::string strName = toolkit::PathToUtf8(toolkit::PathFromUtf8(strPath).filename());
        if (ImGui::MenuItem(strName.c_str()))
        {
            request.strRecentFile = strPath;
        }
        ImGui::SetItemTooltip("%s", strPath.c_str());
        ImGui::PopID();
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Clear List"))
    {
        request.bClearRecent = true;
    }
    ImGui::EndMenu();
}

void DrawFileMenu(const SMenuState& state, SMenuRequest& request)
{
    if (!ImGui::BeginMenu("File"))
    {
        return;
    }
    request.bOpen |= ImGui::MenuItem("Open...", "Ctrl+O");
    DrawRecentFiles(state, request);
    request.bClose |= ImGui::MenuItem("Close", "Ctrl+W", false, state.bFileOpen);
    ImGui::Separator();
    request.bOptions |= ImGui::MenuItem("Options...");
    ImGui::Separator();
    request.bQuit |= ImGui::MenuItem("Quit", "Ctrl+Q");
    ImGui::EndMenu();
}

void DrawViewMenu(const SMenuState& state, SMenuRequest& request)
{
    if (!ImGui::BeginMenu("View"))
    {
        return;
    }
    SPanelVisibility& panels = *state.pPanels;
    ImGui::MenuItem(panel::ENTRIES, nullptr, &panels.bEntries);
    ImGui::MenuItem(panel::TEXTURES, nullptr, &panels.bTextures);
    ImGui::MenuItem(panel::SOUNDS, nullptr, &panels.bSounds);
    ImGui::MenuItem(panel::START, nullptr, &panels.bStart);
    ImGui::MenuItem(panel::TEXTURE, nullptr, &panels.bTexture);
    ImGui::MenuItem(panel::MODEL, nullptr, &panels.bModel);
    ImGui::MenuItem(panel::LEVEL, nullptr, &panels.bLevel);
    ImGui::MenuItem(panel::HEX, nullptr, &panels.bHex);
    ImGui::MenuItem(panel::PROPERTIES, nullptr, &panels.bProperties);
    ImGui::MenuItem(panel::LOG, nullptr, &panels.bLog);
    ImGui::Separator();
    request.bResetLayout |= ImGui::MenuItem("Reset Layout");
    ImGui::EndMenu();
}

// The window chosen; DrawMainMenuBar opens it at the level of the main
// window, so that DrawHelpWindows finds it.
EHelpWindow DrawHelpMenu()
{
    EHelpWindow eWindow = EHelpWindow::NONE;
    if (ImGui::BeginMenu("Help"))
    {
        if (ImGui::MenuItem("Controls"))
        {
            eWindow = EHelpWindow::CONTROLS;
        }
        if (ImGui::MenuItem("Credits"))
        {
            eWindow = EHelpWindow::CREDITS;
        }
        if (ImGui::MenuItem("System Info"))
        {
            eWindow = EHelpWindow::SYSTEM_INFO;
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Project on GitHub"))
        {
            OpenProjectPage();
        }
        ImGui::SetItemTooltip("%s", AMBER_REPOSITORY_URL);
        if (ImGui::MenuItem("About"))
        {
            eWindow = EHelpWindow::ABOUT;
        }
        ImGui::EndMenu();
    }
    return eWindow;
}

} // namespace

SMenuRequest DrawMainMenuBar(const SMenuState& state)
{
    SMenuRequest request;
    // The shortcuts work wherever the keyboard focus is.
    request.bOpen = ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, ImGuiInputFlags_RouteGlobal);
    request.bClose = state.bFileOpen && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_W, ImGuiInputFlags_RouteGlobal);
    request.bQuit = ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Q, ImGuiInputFlags_RouteGlobal);

    EHelpWindow eHelp = EHelpWindow::NONE;
    if (ImGui::BeginMainMenuBar())
    {
        DrawFileMenu(state, request);
        DrawViewMenu(state, request);
        eHelp = DrawHelpMenu();
        ImGui::EndMainMenuBar();
    }
    OpenHelpWindow(eHelp);
    return request;
}

} // namespace amber::explorer
