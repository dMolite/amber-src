/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    menu.cpp
 * Purpose: Main menu and About window of the explorer, see menu.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "menu.hpp"

#include "core/version.hpp"

#include "toolkit/files.hpp"
#include "ui/theme.hpp"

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
    request.bClose = state.bFileOpen && ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_W, ImGuiInputFlags_RouteGlobal);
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
    ImGui::TextColored(ui::palette::AMBER, "Amber Explorer %s", GetVersionText());
    ImGui::TextUnformatted("A dig site for the fossils of Site B.");
    ImGui::TextUnformatted("Part of Amber Render, licensed under GPL-3.0-or-later.");
    ImGui::TextUnformatted(AMBER_COPYRIGHT);
    ImGui::Spacing();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "Trespasser is a trademark of its respective owners.");
    ImGui::TextColored(ui::palette::TEXT_MUTED, "Amber Render is an independent fan project.");
    ImGui::TextColored(ui::palette::TEXT_MUTED,
                       "It is not affiliated with or endorsed by the owners of Trespasser or its original developers.");
    ImGui::Spacing();
    ImGui::TextColored(ui::palette::TEXT_DISABLED, "Dear ImGui %s (MIT)", ImGui::GetVersion());
    ImGui::Separator();
    if (ImGui::Button("Close", ImVec2(120.0F, 0.0F)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
    {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

} // namespace amber::explorer
