/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    help_windows.cpp
 * Purpose: The windows of the Help menu, see help_windows.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "help_windows.hpp"

#include "core/log.hpp"
#include "core/version.hpp"

#include "layout.hpp"
#include "ui/hardware_view.hpp"
#include "ui/theme.hpp"
#include "widgets.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_misc.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

namespace amber::explorer
{

namespace
{

constexpr const char* CONTROLS_POPUP = "Controls";
constexpr const char* CREDITS_POPUP = "Credits";
constexpr const char* SYSTEM_INFO_POPUP = "System Info";
constexpr const char* ABOUT_POPUP = "About";

// The Controls window opens just large enough for its longest group, with
// this many lines of the font to spare. It gets no larger, since more room
// would stay empty; smaller it may get to this part of that size, then its
// lists scroll.
constexpr float CONTROLS_SPARE_LINES = 1.0F;
constexpr float CONTROLS_MIN_SHARE = 0.6F;

// A key or mouse action and what it does.
struct SControl
{
    const char* szInput;
    const char* szAction;
};

// The controls of one place of the explorer.
struct SControlGroup
{
    const char* szName;
    // Where they work, empty if that needs no words.
    const char* szWhere;
    std::span<const SControl> controls;
};

constexpr std::array<SControl, 5> GLOBAL_CONTROLS = {{
    {"Ctrl+O", "Open a level, scene or sound archive"},
    {"Ctrl+W", "Close the open files"},
    {"Ctrl+Q", "Quit"},
    {"Ctrl+F", "Jump to the search of the Entries"},
    {"Esc", "Cancel the loading, close a window"},
}};

constexpr std::array<SControl, 12> LEVEL_CONTROLS = {{
    {"Click", "Select a placement, or clear the selection on nothing"},
    {"Click a loudspeaker", "Select the trigger that plays the sound"},
    {"Esc", "Clear the selection"},
    {"Drag", "Turn the camera, with the left or right button"},
    {"W A S D", "Fly forward, left, back and right"},
    {"Q  E", "Fly down and up"},
    {"Shift", "Fly faster"},
    {"Mouse wheel", "Fly forward and back"},
    {"H", "Show or hide the hidden objects"},
    {"T", "Show or hide the triggers"},
    {"F", "Fly to the selection"},
    {"X", "Next bounds: box, hull, off"},
}};

constexpr std::array<SControl, 1> ENTRIES_CONTROLS = {{
    {"Double click", "Fly to the selected placement in the Level view"},
}};

constexpr std::array<SControl, 2> MODEL_CONTROLS = {{
    {"Drag", "Turn the model"},
    {"Mouse wheel", "Zoom"},
}};

constexpr std::array<SControl, 2> TEXTURE_CONTROLS = {{
    {"Mouse wheel", "Zoom around the mouse"},
    {"Mouse", "Move the light in the Lit view"},
}};

constexpr std::array<SControl, 3> SOUNDS_CONTROLS = {{
    {"Space", "Play or stop, not while typing in the search"},
    {"Enter, double click", "Play the selected sound"},
    {"Click, drag", "Move to a point of the sound in its bar"},
}};

constexpr std::array<SControl, 3> PROPERTIES_CONTROLS = {{
    {"Click", "Mark a cell of a table"},
    {"Ctrl+C", "Copy the marked cell"},
    {"Right click", "Copy a cell or its row"},
}};

constexpr std::array<SControlGroup, 7> CONTROL_GROUPS = {{
    {"General", "in every panel", GLOBAL_CONTROLS},
    {panel::LEVEL, "while the mouse is over the view", LEVEL_CONTROLS},
    {panel::ENTRIES, "in the Level tree", ENTRIES_CONTROLS},
    {panel::MODEL, "", MODEL_CONTROLS},
    {panel::TEXTURE, "", TEXTURE_CONTROLS},
    {panel::SOUNDS, "", SOUNDS_CONTROLS},
    {panel::PROPERTIES, "", PROPERTIES_CONTROLS},
}};

// The people we thank and what for.
struct SCredit
{
    const char* szName;
    const char* szReason;
};

constexpr std::array<SCredit, 2> CREDITS = {{
    {"Nem", "for exchanging and discussing ideas"},
    {"Tatu & TheIdiot", "for custom maps using the .swp file format instead of the .spz"},
}};

// Begins a help window in the middle of the main window; false while it is
// closed.
bool BeginHelpWindow(const char* szPopup, ImGuiWindowFlags eFlags = ImGuiWindowFlags_AlwaysAutoResize)
{
    const ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5F, 0.5F));
    return ImGui::BeginPopupModal(szPopup, nullptr, eFlags);
}

// The height that EndHelpWindow needs below the content.
float GetHelpWindowFooterHeight()
{
    const ImGuiStyle& style = ImGui::GetStyle();
    // The spacing after the content, the separator and the button.
    return ImGui::GetFrameHeightWithSpacing() + style.ItemSpacing.y + style.SeparatorSize;
}

// The Close button at the bottom, then the end of the window.
void EndHelpWindow()
{
    ImGui::Separator();
    if (ImGui::Button("Close", ImVec2(120.0F, 0.0F)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
    {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// What the Controls window needs to show every group without scrolling or
// wrapping, in units of Dear ImGui.
struct SControlsMeasure
{
    float flList = 0.0F;
    float flInput = 0.0F;
    float flAction = 0.0F;
    std::size_t uRows = 0;
};

SControlsMeasure MeasureControls()
{
    SControlsMeasure measure;
    for (const SControlGroup& group : CONTROL_GROUPS)
    {
        measure.flList = std::max(measure.flList, ImGui::CalcTextSize(group.szName).x);
        measure.uRows = std::max(measure.uRows, group.controls.size());
        for (const SControl& control : group.controls)
        {
            measure.flInput = std::max(measure.flInput, ImGui::CalcTextSize(control.szInput).x);
            measure.flAction = std::max(measure.flAction, ImGui::CalcTextSize(control.szAction).x);
        }
    }
    return measure;
}

// The size of the whole window from the parts DrawControlsWindow lays out.
ImVec2 GetControlsWindowSize(const SControlsMeasure& measure, float flFooterHeight)
{
    const ImGuiStyle& style = ImGui::GetStyle();
    const float flSpare = CONTROLS_SPARE_LINES * ImGui::GetFontSize();
    // Two bordered children side by side, the table with two columns.
    const float flTable = measure.flInput + measure.flAction + (style.CellPadding.x * 4.0F);
    const float flWidth = measure.flList + flTable + (style.WindowPadding.x * 6.0F) + style.ItemSpacing.x + flSpare;
    // The header row and the rows of the longest group, under its title.
    const float flRow = ImGui::GetTextLineHeight() + (style.CellPadding.y * 2.0F);
    const float flGroup =
        ImGui::GetTextLineHeightWithSpacing() + style.ItemSpacing.y + (flRow * static_cast<float>(measure.uRows + 1));
    const float flHeight =
        ImGui::GetFrameHeight() + flGroup + flFooterHeight + (style.WindowPadding.y * 4.0F) + flSpare;
    return {flWidth, flHeight};
}

// The controls of one group as a table with a header and striped rows; only
// the rows scroll. The input column is as wide in every group.
void DrawControlTable(const SControlGroup& group, float flInputWidth)
{
    ImGui::TextColored(ui::palette::AMBER, "%s", group.szName);
    if (group.szWhere[0] != '\0')
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", group.szWhere);
    }
    ImGui::Spacing();
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH |
                                            ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_ScrollY |
                                            ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("controls", 2, TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Input", ImGuiTableColumnFlags_WidthFixed, flInputWidth);
    ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();
    for (const SControl& control : group.controls)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(control.szInput);
        ImGui::TableNextColumn();
        // A narrow window wraps the text instead of cutting it.
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::TEXT_MUTED);
        ImGui::TextWrapped("%s", control.szAction);
        ImGui::PopStyleColor();
    }
    ImGui::EndTable();
}

// The groups at the left, the controls of the chosen one at the right, as in
// the Options window.
void DrawControlsWindow()
{
    const SControlsMeasure measure = MeasureControls();
    const float flFooterHeight = GetHelpWindowFooterHeight();
    const ImVec2 size = GetControlsWindowSize(measure, flFooterHeight);
    // Every opening starts at the size that fits.
    ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);
    ImGui::SetNextWindowSizeConstraints(ImVec2(size.x * CONTROLS_MIN_SHARE, size.y * CONTROLS_MIN_SHARE), size);
    if (!BeginHelpWindow(CONTROLS_POPUP, ImGuiWindowFlags_NoSavedSettings))
    {
        return;
    }
    // The group chosen stays while the explorer runs; the window keeps it.
    int& iGroup = *ImGui::GetStateStorage()->GetIntRef(ImGui::GetID("group"), 0);
    auto uGroup = static_cast<std::size_t>(std::clamp(iGroup, 0, static_cast<int>(CONTROL_GROUPS.size()) - 1));
    const float flListWidth = measure.flList + (ImGui::GetStyle().WindowPadding.x * 2.0F);
    if (CategoryList<SControlGroup>("groups", CONTROL_GROUPS, uGroup, ImVec2(flListWidth, -flFooterHeight)))
    {
        iGroup = static_cast<int>(uGroup);
    }
    ImGui::SameLine();
    if (ImGui::BeginChild("group", ImVec2(0.0F, -flFooterHeight), ImGuiChildFlags_Borders))
    {
        DrawControlTable(CONTROL_GROUPS[uGroup], measure.flInput);
    }
    ImGui::EndChild();
    EndHelpWindow();
}

void DrawCreditsWindow()
{
    if (!BeginHelpWindow(CREDITS_POPUP))
    {
        return;
    }
    ImGui::TextColored(ui::palette::AMBER, "Thanks to");
    ImGui::Spacing();
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings;
    if (ImGui::BeginTable("credits", 2, TABLE_FLAGS))
    {
        for (const SCredit& credit : CREDITS)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(credit.szName);
            ImGui::TableNextColumn();
            ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", credit.szReason);
        }
        ImGui::EndTable();
    }
    ImGui::Spacing();
    EndHelpWindow();
}

// The graphics card, the computer and the sound output, asked anew while the window is open.
void DrawSystemInfoWindow(const CRenderContext& renderContext, const CAudioDevice& audio)
{
    if (!BeginHelpWindow(SYSTEM_INFO_POPUP))
    {
        return;
    }
    ImGui::TextColored(ui::palette::AMBER, "Graphics card and computer");
    ImGui::TextColored(ui::palette::TEXT_MUTED, "Please add this list to a report of a problem.");
    ImGui::Spacing();
    ui::DrawHardware(ui::DescribeHardware(renderContext, &audio));
    ImGui::Spacing();
    EndHelpWindow();
}

void DrawAboutWindow()
{
    if (!BeginHelpWindow(ABOUT_POPUP))
    {
        return;
    }
    ImGui::TextColored(ui::palette::AMBER, "Amber Explorer %s", GetVersionText());
    ImGui::TextUnformatted("A dig site for the fossils of Site B.");
    ImGui::TextUnformatted("Part of Amber Render, licensed under GPL-3.0-or-later.");
    ImGui::TextUnformatted(AMBER_COPYRIGHT);
    ImGui::TextLinkOpenURL(AMBER_REPOSITORY_URL);
    ImGui::Spacing();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "Trespasser is a trademark of its respective owners.");
    ImGui::TextColored(ui::palette::TEXT_MUTED, "Amber Render is an independent fan project.");
    ImGui::TextColored(ui::palette::TEXT_MUTED,
                       "It is not affiliated with or endorsed by the owners of Trespasser or its original developers.");
    ImGui::Spacing();
    ImGui::TextColored(ui::palette::TEXT_DISABLED, "Dear ImGui %s (MIT)", ImGui::GetVersion());
    EndHelpWindow();
}

} // namespace

void OpenHelpWindow(EHelpWindow eWindow)
{
    switch (eWindow)
    {
        case EHelpWindow::NONE:
            break;
        case EHelpWindow::CONTROLS:
            ImGui::OpenPopup(CONTROLS_POPUP);
            break;
        case EHelpWindow::CREDITS:
            ImGui::OpenPopup(CREDITS_POPUP);
            break;
        case EHelpWindow::SYSTEM_INFO:
            ImGui::OpenPopup(SYSTEM_INFO_POPUP);
            break;
        case EHelpWindow::ABOUT:
            ImGui::OpenPopup(ABOUT_POPUP);
            break;
    }
}

void OpenProjectPage()
{
    if (SDL_OpenURL(AMBER_REPOSITORY_URL))
    {
        LogDebug("Opened {} in the browser", AMBER_REPOSITORY_URL);
    }
    else
    {
        LogWarning("Cannot open {}: {}", AMBER_REPOSITORY_URL, SDL_GetError());
    }
}

void DrawHelpWindows(const CRenderContext& renderContext, const CAudioDevice& audio)
{
    DrawControlsWindow();
    DrawCreditsWindow();
    DrawSystemInfoWindow(renderContext, audio);
    DrawAboutWindow();
}

} // namespace amber::explorer
