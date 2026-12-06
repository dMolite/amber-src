/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    menu.cpp
 * Purpose: Main menu and About window of the explorer, see menu.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "menu.hpp"

#include "theme.hpp"
#include "toolkit/files.hpp"

#include <imgui.h>

namespace amber::explorer
{

namespace
{

constexpr const char* ABOUT_POPUP = "About";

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
    request.bClose |= ImGui::MenuItem("Close", "Ctrl+W", false, state.bLevelOpen);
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
    ImGui::MenuItem(panel::START, nullptr, &panels.bStart);
    ImGui::MenuItem(panel::TEXTURE, nullptr, &panels.bTexture);
    ImGui::MenuItem(panel::HEX, nullptr, &panels.bHex);
    ImGui::MenuItem(panel::PROPERTIES, nullptr, &panels.bProperties);
    ImGui::MenuItem(panel::LOG, nullptr, &panels.bLog);
    ImGui::Separator();
    request.bResetLayout |= ImGui::MenuItem("Reset Layout");
    ImGui::Separator();
    ImGui::MenuItem("Render Test", nullptr, &panels.bRenderTest);
    ImGui::MenuItem("Dear ImGui Demo", nullptr, &panels.bDemo);
    ImGui::EndMenu();
}

// Opens the popup at the level of the main window, so that DrawAboutWindow
// finds it.
bool DrawHelpMenu()
{
    bool bAbout = false;
    if (ImGui::BeginMenu("Help"))
    {
        bAbout = ImGui::MenuItem("About");
        ImGui::EndMenu();
    }
    return bAbout;
}

} // namespace

SMenuRequest DrawMainMenuBar(const SMenuState& state)
{
    SMenuRequest request;
    // The shortcuts work wherever the keyboard focus is.
    request.bOpen = ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, ImGuiInputFlags_RouteGlobal);
    request.bClose = state.bLevelOpen && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_W, ImGuiInputFlags_RouteGlobal);
    request.bQuit = ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Q, ImGuiInputFlags_RouteGlobal);

    bool bAbout = false;
    if (ImGui::BeginMainMenuBar())
    {
        DrawFileMenu(state, request);
        DrawViewMenu(state, request);
        bAbout = DrawHelpMenu();
        ImGui::EndMainMenuBar();
    }
    if (bAbout)
    {
        ImGui::OpenPopup(ABOUT_POPUP);
    }
    return request;
}

void DrawAboutWindow()
{
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    if (!ImGui::BeginPopupModal(ABOUT_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        return;
    }
    ImGui::TextColored(palette::AMBER, "Amber Explorer %s", AMBER_VERSION);
    ImGui::TextUnformatted("Looks into the files of Trespasser (1998).");
    ImGui::TextUnformatted("Part of Amber Render, licensed under GPL-3.0-or-later.");
    ImGui::Spacing();
    ImGui::TextColored(palette::TEXT_MUTED, "No game data is included. The explorer reads the files of your");
    ImGui::TextColored(palette::TEXT_MUTED, "own copy of the game. It only writes files when you tell it to;");
    ImGui::TextColored(palette::TEXT_MUTED, "keep a backup before you save over original files. Files you");
    ImGui::TextColored(palette::TEXT_MUTED, "export from it are for your own use only.");
    ImGui::Spacing();
    ImGui::TextColored(palette::TEXT_DISABLED, "Dear ImGui %s (MIT)", ImGui::GetVersion());
    ImGui::Separator();
    if (ImGui::Button("Close", ImVec2(120.0F, 0.0F)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
    {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace amber::explorer
