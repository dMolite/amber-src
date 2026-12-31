/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    debug_overlay.cpp
 * Purpose: Windows of Dear ImGui over the picture of the viewers.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/debug_overlay.hpp"

#include "core/log.hpp"
#include "engine/level_sounds.hpp"
#include "engine/level_triggers.hpp"
#include "engine/sound_list.hpp"
#include "engine/trigger_sounds.hpp"
#include "formats/text.hpp"
#include "render/render_context.hpp"
#include "render/view_settings.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/trigger_rules.hpp"
#include "ui/hardware_view.hpp"
#include "ui/sound_triggers.hpp"
#include "ui/theme.hpp"
#include "ui/toggle_button.hpp"
#include "ui/view_choices.hpp"
#include "ui/view_marker.hpp"
#include "viewer/model_viewer.hpp"
#include "viewer/world_viewer.hpp"
#include "world/trigger_states.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <span>
#include <utility>

namespace amber
{

namespace
{

// The size of the windows that do not follow what they hold: the width in lines
// of text, the height in parts of the picture.
constexpr float SELECTION_WIDTH = 28.0F;
constexpr float PLACEMENTS_WIDTH = 24.0F;
constexpr float TRIGGERS_WIDTH = 30.0F;
constexpr float SOUNDS_WIDTH = 42.0F;
constexpr float SOUNDS_HEIGHT = 0.4F;
// In seconds. So long the list of sounds tells of music that was left out.
constexpr double LEFT_OUT_TIME = 10.0;
constexpr float LIST_HEIGHT = 0.5F;
constexpr float FRAME_RATE_ALPHA = 0.6F;
// Where the options of a choice begin in the menu, times the size of the font.
constexpr float MENU_NAME_WIDTH = 4.5F;

struct SKey
{
    const char* szKey;
    const char* szEffect;
};

// See docs/controls.md.
constexpr std::array<SKey, 6> COMMON_KEYS{{
    {"F12", "shows and hides the bar and its windows"},
    {"F2", "opens and closes the console, as does the key left of the 1"},
    {"Esc", "closes the menu, clears the selection, then hides the bar"},
    {"Drag", "turns the camera or the model"},
    {"T", "textures or their colors"},
    {"B", "relief"},
}};
constexpr std::array<SKey, 10> LEVEL_KEYS{{
    {"F1", "shows the hint of the game"},
    {"W A S D", "move, with Shift faster"},
    {"Space, Ctrl", "up and down"},
    {"V", "switches between flying and walking"},
    {"Click, I", "selects an object"},
    {"G", "terrain: off, surface, grid"},
    {"F", "fog and sky"},
    {"H", "objects the game does not draw"},
    {"K", "volumes of the triggers"},
    {"X", "bounds: off, box, hull"},
}};
constexpr std::array<SKey, 3> MODEL_KEYS{{
    {"Left, Right", "previous and next model"},
    {"W, S", "zoom"},
    {"Space", "wireframe"},
}};

// Rows of a table.
void DrawKeys(std::span<const SKey> keys)
{
    for (const SKey& key : keys)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextColored(ui::palette::AMBER, "%s", key.szKey);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(key.szEffect);
    }
}

// The free space around the text at the top right.
ImVec2 GetCornerPadding()
{
    const float flFontSize = ImGui::GetFontSize();
    return {flFontSize * 0.5F, flFontSize * 0.2F};
}

// The key of the line of the menu that was just begun, at its right.
void DrawMenuKey(const char* szKey)
{
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", szKey);
}

// Starts a line of the menu with the name of a choice, whose options follow.
void BeginMenuChoice(const char* szName)
{
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", szName);
    ImGui::SameLine(ImGui::GetFontSize() * MENU_NAME_WIDTH);
}

// The keys beside the settings are those of docs/controls.md.
void DrawViewMenu(SViewSettings& settings, const SViewAbilities& abilities, bool bModels)
{
    struct SSwitch
    {
        const char* szName;
        bool* pOn;
        const char* szKey;
        const char* szTooltip;
        bool bForModels = false;
    };
    const std::array<SSwitch, 6> switches{{
        {"Wireframe", &settings.bWireframe, bModels ? "Space" : "",
         "The edges of the objects, and the grid of the terrain while it is shown", true},
        {"Relief", &settings.bRelief, "B", "Lights textures with a relief by it", true},
        {"Fog", &settings.bFog, "F", "The fog of the level; F switches fog and sky together"},
        {"Sky", &settings.bSky, "F", "The clouds of the level; F switches fog and sky together"},
        {"Hidden objects", &settings.bHidden, "H", "Objects the game does not draw, in a helper color"},
        {"Triggers", &settings.bTriggers, "K", "The volumes of the triggers"},
    }};
    if (!ImGui::BeginTable("view", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings))
    {
        return;
    }
    BeginMenuChoice("Style");
    ui::DrawStyleChoice(settings.eStyle, abilities.bTextures);
    DrawMenuKey("T");
    BeginMenuChoice("Terrain");
    ui::DrawTerrainChoice(settings, abilities);
    DrawMenuKey("G");
    BeginMenuChoice("Bounds");
    // A single model has only the settings that are its own too.
    ImGui::BeginDisabled(bModels);
    ui::DrawBoundsChoice(settings);
    ImGui::EndDisabled();
    DrawMenuKey("X");
    for (const SSwitch& entry : switches)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::BeginDisabled(bModels && !entry.bForModels);
        ImGui::Checkbox(entry.szName, entry.pOn);
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", entry.szTooltip);
        DrawMenuKey(entry.szKey);
    }
    ImGui::EndTable();
}

// Where a window has nothing to show.
void DrawNoLevel()
{
    ImGui::TextColored(ui::palette::TEXT_DISABLED, "No level is open, map <name> in the console opens one");
}

void DrawTimes(const SFrameReport& report)
{
    constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("frame_times", 4, TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupColumn("ms");
    ImGui::TableSetupColumn("Average");
    ImGui::TableSetupColumn("99 %");
    ImGui::TableSetupColumn("Max");
    ImGui::TableHeadersRow();
    for (const STimeRow& row : GetTimeRows(report))
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.szName);
        ImGui::SetItemTooltip("%s", row.szTooltip);
        for (const double dValue : {row.times.dAverage, row.times.dHigh, row.times.dMax})
        {
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", dValue);
        }
    }
    ImGui::EndTable();
}

// For a column of a table.
const char* GetConditionName(toolkit::ETriggerCondition eCondition)
{
    switch (eCondition)
    {
        case toolkit::ETriggerCondition::START:
            return "Start";
        case toolkit::ETriggerCondition::PLAYER_ENTERS:
            return "Enter";
        case toolkit::ETriggerCondition::PLAYER_INSIDE:
            return "Inside";
        case toolkit::ETriggerCondition::PLAYER_LEAVES:
            return "Leave";
        case toolkit::ETriggerCondition::TIMER:
            return "Timer";
    }
    return "";
}

const char* DescribeCondition(toolkit::ETriggerCondition eCondition)
{
    switch (eCondition)
    {
        case toolkit::ETriggerCondition::START:
            return "Fires when the level starts";
        case toolkit::ETriggerCondition::PLAYER_ENTERS:
            return "Fires when the player enters";
        case toolkit::ETriggerCondition::PLAYER_INSIDE:
            return "Fires while the player is inside";
        case toolkit::ETriggerCondition::PLAYER_LEAVES:
            return "Fires when the player leaves";
        case toolkit::ETriggerCondition::TIMER:
            return "Fires again and again after some time";
    }
    return "";
}

// Positions in the list of triggers, in the order to show them: those that
// fired, the last one first, then the others that notice the player, then the
// rest if bAll.
std::vector<std::size_t> SortTriggers(const std::vector<STriggerState>& vecStates, bool bAll)
{
    std::vector<std::size_t> vecShown;
    for (std::size_t i = 0; i < vecStates.size(); ++i)
    {
        if (bAll || vecStates[i].bInside || vecStates[i].uFired > 0)
        {
            vecShown.push_back(i);
        }
    }
    std::ranges::stable_sort(vecShown,
                             [&vecStates](std::size_t uLeft, std::size_t uRight)
                             {
                                 const STriggerState& left = vecStates[uLeft];
                                 const STriggerState& right = vecStates[uRight];
                                 if (left.uFired > 0 && right.uFired > 0)
                                 {
                                     return left.dSinceFired < right.dSinceFired;
                                 }
                                 if ((left.uFired > 0) != (right.uFired > 0))
                                 {
                                     return left.uFired > 0;
                                 }
                                 return left.bInside && !right.bInside;
                             });
    return vecShown;
}

// Its FireExpression keeps it from firing.
bool Waits(const STriggerState& state)
{
    return state.eExpression == EExpression::FAILS || state.eExpression == EExpression::UNKNOWN;
}

// The cells behind the name.
void DrawTriggerCells(const toolkit::STriggerRule& rule, const STriggerState& state)
{
    ImGui::TableNextColumn();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", GetConditionName(rule.eCondition));
    ImGui::TableNextColumn();
    ImGui::Text("%u", state.uFired);
    ImGui::TableNextColumn();
    if (state.iFiresLeft != 0 && Waits(state))
    {
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "waits");
    }
    else if (state.iFiresLeft < 0)
    {
        ImGui::TextColored(ui::palette::TEXT_MUTED, "always");
    }
    else
    {
        ImGui::Text("%d", state.iFiresLeft);
    }
    ImGui::TableNextColumn();
    if (state.uFired > 0)
    {
        ImGui::Text("%.0f s ago", state.dSinceFired);
    }
}

// A ring around the selection, or an arrow to it while it is out of view, and
// the lines between triggers and what they name.
void DrawSelectionMarker(const CWorldViewer& world)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0F || io.DisplaySize.y <= 0.0F)
    {
        return;
    }
    const float flAspect = io.DisplaySize.x / io.DisplaySize.y;
    for (const SViewLine& line : world.GetTriggerLines(flAspect))
    {
        ui::DrawViewLink(*ImGui::GetBackgroundDrawList(), ImVec2(0.0F, 0.0F), io.DisplaySize, {line.flX0, line.flY0},
                         {line.flX1, line.flY1}, ui::palette::TRIGGER);
    }
    const std::optional<SViewCircle> circle = world.GetSelectionCircle(flAspect);
    if (!circle)
    {
        return;
    }
    const std::string strDistance = std::format("{:.0f} m", circle->flDistance);
    ui::DrawViewMarker(
        *ImGui::GetBackgroundDrawList(), ImVec2(0.0F, 0.0F), io.DisplaySize,
        {circle->flX, circle->flY, circle->flRadius, circle->flDistance, circle->bInFront, strDistance.c_str()});
}

} // namespace

std::array<STimeRow, 5> GetTimeRows(const SFrameReport& report)
{
    return {{
        {"Frame", "From the start of one frame to the next, waiting for V-Sync included", report.frame},
        {"Update", "Events and steps of the game: our own work, without OpenGL", report.update},
        {"Render", "Drawing up to Present; may hold waiting for the driver when its queue is full", report.render},
        {"GPU world", "The graphics card drawing the level or model and copying it into the window", report.worldGpu},
        {"GPU overlay", "The graphics card drawing this overlay and the console", report.overlayGpu},
    }};
}

std::string DescribeDrawCounts(const SDrawCounts& counts)
{
    return std::format("{} draw calls, {} meshes in {} copies, {} triangles", counts.uDrawCalls, counts.uMeshes,
                       counts.uCopies, counts.uTriangles);
}

std::string DescribeTriggerState(const toolkit::STriggerRule& rule, const STriggerState& state)
{
    std::string strText = DescribeCondition(rule.eCondition);
    switch (state.eExpression)
    {
        case EExpression::NONE:
            break;
        case EExpression::HOLDS:
            strText += " and its FireExpression holds, as it does now";
            break;
        case EExpression::FAILS:
            strText += " and its FireExpression holds, which it does not now";
            break;
        case EExpression::UNKNOWN:
            return strText + " and its FireExpression holds, which asks for triggers that do not fire yet";
    }
    if (state.uFired > 0)
    {
        strText += state.uFired == 1 ? ", fired once" : std::format(", fired {} times", state.uFired);
    }
    if (state.iFiresLeft == 0)
    {
        // The scene file may say so from the start.
        return strText + (state.uFired > 0 ? ", not again" : ", but its count is used up");
    }
    if (state.iFiresLeft > 0)
    {
        strText += std::format(", {} left", state.iFiresLeft);
    }
    if (state.uFired > 0 && state.dPause > 0.0)
    {
        strText += std::format(", again in {:.1f} s at the earliest", state.dPause);
    }
    return strText;
}

CDebugOverlay::CDebugOverlay(CRenderContext& renderContext, const CAudioDevice& audio, CLevelSounds& sounds,
                             CTriggerSounds& triggerSounds, CLevelTriggers& levelTriggers, SViewSettings& viewSettings,
                             const SFrameReport& report, std::string strVersion)
    : m_renderContext(renderContext), m_audio(audio), m_sounds(sounds), m_triggerSounds(triggerSounds),
      m_levelTriggers(levelTriggers), m_viewSettings(viewSettings), m_report(report),
      m_strVersion(std::move(strVersion))
{
}

void CDebugOverlay::Reset()
{
    if (m_shownSelection)
    {
        m_shownSelection.reset();
        m_bSelection = false;
    }
    m_pointedSound.reset();
    m_bFoundValid = false;
}

void CDebugOverlay::DrawSounds(const CWorldViewer& world, const CTexture& picture, bool bPoint)
{
    m_pointedSound.reset();
    const ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0F || io.DisplaySize.y <= 0.0F)
    {
        return;
    }
    const ui::SSoundTriggerScene scene{world.GetWorld(), world.GetTriggers(), world.GetStructure(), world.GetCamera()};
    m_pointedSound = ui::DrawSoundTriggers(*ImGui::GetBackgroundDrawList(), ImVec2(0.0F, 0.0F), io.DisplaySize, scene,
                                           ui::palette::SOUND, picture, bPoint && !io.WantCaptureMouse);
}

void CDebugOverlay::Draw(CWorldViewer* pWorld, const CModelViewer* pViewer, bool bLocation)
{
    FollowSelection(pWorld);
    DrawBar(pWorld, pViewer);
    DrawCorner(true, bLocation && pWorld != nullptr ? std::optional(pWorld->GetCamera().position) : std::nullopt);
    if (pWorld != nullptr)
    {
        DrawSelectionMarker(*pWorld);
    }
    if (m_bPerformance)
    {
        DrawPerformance();
    }
    if (m_bPlacements)
    {
        DrawPlacements(pWorld);
    }
    if (m_bTriggers)
    {
        DrawTriggers(pWorld);
    }
    if (m_bSounds)
    {
        DrawSoundWindow(pWorld);
    }
    if (m_bSelection)
    {
        DrawSelection(pWorld);
    }
    if (m_bHardware)
    {
        DrawHardware();
    }
    if (m_bHelp)
    {
        DrawHelp(pViewer != nullptr);
    }
}

bool CDebugOverlay::CloseMenu()
{
    m_bCloseMenu = m_bMenuOpen;
    return m_bMenuOpen;
}

void CDebugOverlay::DrawBar(const CWorldViewer* pWorld, const CModelViewer* pViewer)
{
    struct SButton
    {
        const char* szName;
        bool* pOpen;
        const char* szTooltip;
    };
    const std::array<SButton, 7> buttons{{
        {"Performance", &m_bPerformance, "The frame rate and the times of the frames"},
        {"Placements", &m_bPlacements, "Searches the objects of the level"},
        {"Triggers", &m_bTriggers, "The triggers that fire by themselves, and how often they did"},
        {"Sounds", &m_bSounds, "What plays in the level and what waits"},
        {"Selected", &m_bSelection, "The object selected in the level"},
        {"Hardware", &m_bHardware, "The graphics card and the computer"},
        {"Help", &m_bHelp, "The keys and the version of the program"},
    }};
    m_flBarHeight = ImGui::GetTextLineHeight() + (2.0F * ImGui::GetStyle().WindowPadding.y);
    constexpr ImGuiWindowFlags WINDOW_FLAGS =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;
    if (ImGui::BeginViewportSideBar("##bar", nullptr, ImGuiDir_Up, m_flBarHeight, WINDOW_FLAGS))
    {
        // The console slides out from behind it.
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
        DrawRenderMenu(pWorld, pViewer);
        for (const SButton& button : buttons)
        {
            ImGui::SameLine();
            ui::ToggleButton(button.szName, *button.pOpen, ui::palette::AMBER);
            ImGui::SetItemTooltip("%s", button.szTooltip);
        }
        if (ImGui::IsWindowFocused() && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            // The click took the keyboard, which an open console gets back.
            ImGui::SetWindowFocus(nullptr);
        }
    }
    ImGui::End();
}

void CDebugOverlay::DrawRenderMenu(const CWorldViewer* pWorld, const CModelViewer* pViewer)
{
    constexpr const char* MENU = "render_menu";
    if (m_bCloseMenu)
    {
        ImGui::ClosePopupsExceptModals();
        m_bCloseMenu = false;
    }
    if (ui::MenuButton("Render", ImGui::IsPopupOpen(MENU), ui::palette::AMBER))
    {
        ImGui::OpenPopup(MENU);
    }
    ImGui::SetItemTooltip("How the level is shown");
    ImGui::SetNextWindowPos(ImVec2(ImGui::GetItemRectMin().x, m_flBarHeight));
    m_bMenuOpen = ImGui::BeginPopup(MENU);
    if (!m_bMenuOpen)
    {
        return;
    }
    SViewAbilities abilities;
    if (pWorld != nullptr)
    {
        abilities = pWorld->GetAbilities();
    }
    else if (pViewer != nullptr)
    {
        abilities = pViewer->GetAbilities();
    }
    DrawViewMenu(m_viewSettings, abilities, pViewer != nullptr);
    ImGui::EndPopup();
}

void CDebugOverlay::DrawCorner(bool bFrameRate, const std::optional<SVector3>& location)
{
    m_iCornerLines = location ? 2 : 1;
    // Not before the first second is over.
    bFrameRate = bFrameRate && m_report.dFramesPerSecond > 0.0;
    if (!bFrameRate && !location)
    {
        return;
    }
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport.WorkPos.x + viewport.WorkSize.x, viewport.WorkPos.y), ImGuiCond_Always,
                            ImVec2(1.0F, 0.0F));
    ImGui::SetNextWindowBgAlpha(FRAME_RATE_ALPHA);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, GetCornerPadding());
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1.0F, 1.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0F);
    constexpr ImGuiWindowFlags WINDOW_FLAGS = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                              ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
                                              ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                              ImGuiWindowFlags_NoBringToFrontOnFocus;
    if (ImGui::Begin("##corner", nullptr, WINDOW_FLAGS))
    {
        if (bFrameRate)
        {
            ImGui::TextColored(ui::palette::AMBER, "%.0f FPS", m_report.dFramesPerSecond);
            ImGui::SameLine();
            ImGui::Text("%.2f ms", m_report.frame.dAverage);
        }
        if (location)
        {
            // As exact as the original game shows it.
            ImGui::Text("%.1f %.1f %.1f", location->flX, location->flY, location->flZ);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
}

void CDebugOverlay::FollowSelection(const CWorldViewer* pWorld)
{
    const std::optional<std::size_t> selection = pWorld != nullptr ? pWorld->GetSelectedPlacement() : std::nullopt;
    if (selection != m_shownSelection)
    {
        m_shownSelection = selection;
        m_bSelection = selection.has_value();
        m_detailsView.Reset();
    }
}

void CDebugOverlay::PlaceNextWindow(float flX, float flY) const
{
    const ImVec2 picture = ImGui::GetIO().DisplaySize;
    const float flMargin = ImGui::GetFontSize();
    const float flCorner = (static_cast<float>(m_iCornerLines) * ImGui::GetTextLineHeightWithSpacing()) -
                           ImGui::GetStyle().ItemSpacing.y + (2.0F * GetCornerPadding().y);
    const ImVec2 position(std::lerp(flMargin, picture.x - flMargin, flX),
                          std::lerp(m_flBarHeight + flCorner + flMargin, picture.y - flMargin, flY));
    ImGui::SetNextWindowPos(position, ImGuiCond_FirstUseEver, ImVec2(flX, flY));
}

void CDebugOverlay::DrawPerformance()
{
    PlaceNextWindow(0.0F, 1.0F);
    if (ImGui::Begin("Performance", &m_bPerformance, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextColored(ui::palette::AMBER, "%.0f frames/s", m_report.dFramesPerSecond);
        ImGui::SameLine();
        bool bVSync = m_renderContext.IsVSync();
        if (ImGui::Checkbox("V-Sync", &bVSync))
        {
            m_renderContext.SetVSync(bVSync);
            LogInfo("V-Sync {}", m_renderContext.IsVSync() ? "on" : "off");
        }
        ImGui::SetItemTooltip("Waits for the screen; off, the frames show what the computer can do");
        DrawTimes(m_report);
        ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", DescribeDrawCounts(m_report.drawCounts).c_str());
    }
    ImGui::End();
}

void CDebugOverlay::DrawHardware()
{
    PlaceNextWindow(1.0F, 1.0F);
    if (ImGui::Begin("Hardware", &m_bHardware, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ui::DrawHardware(ui::DescribeHardware(m_renderContext, &m_audio));
    }
    ImGui::End();
}

void CDebugOverlay::DrawHelp(bool bModels)
{
    // Between the two beside it.
    PlaceNextWindow(0.42F, 1.0F);
    if (ImGui::Begin("Help", &m_bHelp, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextColored(ui::palette::TEXT_MUTED, "Amber Render %s", m_strVersion.c_str());
        ImGui::Separator();
        if (ImGui::BeginTable("keys", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings))
        {
            DrawKeys(COMMON_KEYS);
            DrawKeys(bModels ? std::span<const SKey>(MODEL_KEYS) : std::span<const SKey>(LEVEL_KEYS));
            ImGui::EndTable();
        }
    }
    ImGui::End();
}

void CDebugOverlay::DrawPlacements(CWorldViewer* pWorld)
{
    PlaceNextWindow(0.0F, 0.0F);
    ImGui::SetNextWindowSize(
        ImVec2(ImGui::GetFontSize() * PLACEMENTS_WIDTH, ImGui::GetIO().DisplaySize.y * LIST_HEIGHT),
        ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Placements", &m_bPlacements))
    {
        if (pWorld != nullptr)
        {
            DrawPlacementList(*pWorld);
        }
        else
        {
            DrawNoLevel();
        }
    }
    ImGui::End();
}

void CDebugOverlay::DrawPlacementList(CWorldViewer& world)
{
    const std::vector<SPlacementRow>& vecRows = world.GetPlacementRows();
    ImGui::Checkbox("Triggers", &m_bTriggersOnly);
    ImGui::SetItemTooltip("Only triggers; K shows their volumes");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1.0F);
    ImGui::InputTextWithHint("##search", "Search name or class", m_szSearch.data(), m_szSearch.size());
    // Searched again only when the text or the setting changes.
    const std::string strSearch = formats::ToLower(m_szSearch.data());
    if (!m_bFoundValid || strSearch != m_strFoundFor || m_bTriggersOnly != m_bFoundTriggersOnly)
    {
        m_vecFound.clear();
        for (std::size_t i = 0; i < vecRows.size(); ++i)
        {
            const bool bKind = !m_bTriggersOnly || toolkit::IsTriggerClass(vecRows[i].strClass);
            if (bKind && vecRows[i].strSearch.find(strSearch) != std::string::npos)
            {
                m_vecFound.push_back(i);
            }
        }
        m_strFoundFor = strSearch;
        m_bFoundTriggersOnly = m_bTriggersOnly;
        m_bFoundValid = true;
    }
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu of %zu placements", m_vecFound.size(), vecRows.size());
    constexpr ImGuiTableFlags TABLE_FLAGS =
        ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_NoSavedSettings;
    if (ImGui::BeginTable("placements", 2, TABLE_FLAGS))
    {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Class", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        const std::optional<std::size_t> selected = world.GetSelectedPlacement();
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(m_vecFound.size()));
        while (clipper.Step())
        {
            for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
            {
                const std::size_t uPlacement = m_vecFound[static_cast<std::size_t>(iRow)];
                const SPlacementRow& row = vecRows[uPlacement];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID(iRow);
                if (ImGui::Selectable(row.strName.c_str(), selected == uPlacement, ImGuiSelectableFlags_SpanAllColumns))
                {
                    world.SelectPlacement(uPlacement);
                    world.FlyToSelection();
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", row.strClass.c_str());
            }
        }
        ImGui::EndTable();
    }
}

void CDebugOverlay::DrawTriggers(CWorldViewer* pWorld)
{
    PlaceNextWindow(0.0F, 0.0F);
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * TRIGGERS_WIDTH, ImGui::GetIO().DisplaySize.y * LIST_HEIGHT),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Triggers", &m_bTriggers))
    {
        if (pWorld != nullptr)
        {
            DrawTriggerList(*pWorld);
        }
        else
        {
            DrawNoLevel();
        }
    }
    ImGui::End();
}

void CDebugOverlay::DrawTriggerList(CWorldViewer& world)
{
    bool bFire = m_levelTriggers.IsEnabled();
    if (ImGui::Checkbox("Fire", &bFire))
    {
        m_levelTriggers.SetEnabled(bFire);
    }
    ImGui::SetItemTooltip("Triggers fire by themselves, as g_triggers in the console");
    ImGui::SameLine();
    ImGui::Checkbox("Show All", &m_bAllTriggers);
    ImGui::SetItemTooltip("Also those that did not fire and do not notice the player");
    ImGui::SameLine();
    if (ImGui::Button("Start Over"))
    {
        m_levelTriggers.Reset();
    }
    ImGui::SetItemTooltip("As if the level had just begun, as resettriggers in the console");

    const std::vector<SWatchedTrigger>& vecTriggers = m_levelTriggers.GetStates().GetTriggers();
    const std::vector<STriggerState>& vecStates = m_levelTriggers.GetStates().GetStates();
    const std::vector<SPlacementRow>& vecRows = world.GetPlacementRows();
    const std::vector<std::size_t> vecShown = SortTriggers(vecStates, m_bAllTriggers);
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu of %zu triggers, green notices the player", vecShown.size(),
                       vecTriggers.size());
    constexpr ImGuiTableFlags TABLE_FLAGS =
        ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("triggers", 5, TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 3.0F);
    for (const char* szColumn : {"Fires On", "Fired", "Left", "Last"})
    {
        ImGui::TableSetupColumn(szColumn, ImGuiTableColumnFlags_WidthStretch, 1.0F);
    }
    ImGui::TableHeadersRow();
    const std::optional<std::size_t> selected = world.GetSelectedPlacement();
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(vecShown.size()));
    while (clipper.Step())
    {
        for (int iRow = clipper.DisplayStart; iRow < clipper.DisplayEnd; ++iRow)
        {
            const std::size_t uTrigger = vecShown[static_cast<std::size_t>(iRow)];
            const SWatchedTrigger& trigger = vecTriggers[uTrigger];
            const STriggerState& state = vecStates[uTrigger];
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            // Of the trigger and not of the row, as the order changes.
            ImGui::PushID(static_cast<int>(uTrigger));
            ImGui::PushStyleColor(ImGuiCol_Text, state.bInside ? ui::palette::SOUND : ui::palette::TEXT);
            const bool bChosen = ImGui::Selectable(vecRows[trigger.uPlacement].strName.c_str(),
                                                   selected == trigger.uPlacement, ImGuiSelectableFlags_SpanAllColumns);
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", DescribeTriggerState(trigger.rule, state).c_str());
            ImGui::PopID();
            if (bChosen)
            {
                // Flying there would let other triggers fire.
                world.SelectPlacement(trigger.uPlacement);
                m_bSelection = true;
            }
            DrawTriggerCells(trigger.rule, state);
        }
    }
    ImGui::EndTable();
}

void CDebugOverlay::DrawSoundWindow(CWorldViewer* pWorld)
{
    PlaceNextWindow(0.0F, 1.0F);
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * SOUNDS_WIDTH, ImGui::GetIO().DisplaySize.y * SOUNDS_HEIGHT),
                             ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Sounds", &m_bSounds))
    {
        if (pWorld != nullptr)
        {
            DrawSoundList(*pWorld);
        }
        else
        {
            DrawNoLevel();
        }
    }
    ImGui::End();
}

void CDebugOverlay::DrawSoundList(CWorldViewer& world)
{
    const std::vector<SPlacementRow>& vecPlacements = world.GetPlacementRows();
    if (ImGui::Button("Stop All"))
    {
        m_triggerSounds.StopAll();
        m_sounds.StopAll();
    }
    ImGui::SetItemTooltip("As stopsound in the console");
    const std::vector<SSoundRow> vecRows = GetSoundRows(m_sounds, m_triggerSounds);
    const auto iPlaying = std::ranges::count_if(vecRows, [](const SSoundRow& row) { return row.uSound != 0; });
    ImGui::SameLine();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%d playing, %d waiting", static_cast<int>(iPlaying),
                       static_cast<int>(std::ssize(vecRows) - iPlaying));
    if (const std::optional<SLeftOutMusic>& music = m_triggerSounds.GetLeftOutMusic();
        music && music->dSince < LEFT_OUT_TIME)
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::AMBER, "Left out, as other music plays: %s", music->strName.c_str());
        ImGui::SetItemTooltip("%s", vecPlacements[music->uPlacement].strName.c_str());
    }
    constexpr ImGuiTableFlags TABLE_FLAGS =
        ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("sounds", 6, TABLE_FLAGS))
    {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Kind", ImGuiTableColumnFlags_WidthStretch, 1.1F);
    ImGui::TableSetupColumn("Sound", ImGuiTableColumnFlags_WidthStretch, 3.0F);
    ImGui::TableSetupColumn("Trigger", ImGuiTableColumnFlags_WidthStretch, 3.0F);
    ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthStretch, 2.0F);
    ImGui::TableSetupColumn("Level", ImGuiTableColumnFlags_WidthStretch, 1.0F);
    ImGui::TableSetupColumn("##stop", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableHeadersRow();
    for (std::size_t i = 0; i < vecRows.size(); ++i)
    {
        const SSoundRow& row = vecRows[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        const bool bHeard = row.uSound != 0 && !row.bSilent;
        ImGui::PushStyleColor(ImGuiCol_Text, bHeard ? ui::palette::TEXT : ui::palette::TEXT_DISABLED);
        constexpr ImGuiSelectableFlags ROW_FLAGS =
            ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap;
        const bool bSelected = row.placement && world.GetSelectedPlacement() == row.placement;
        if (ImGui::Selectable(row.szKind, bSelected, ROW_FLAGS) && row.placement)
        {
            world.SelectPlacement(*row.placement);
            m_bSelection = true;
        }
        for (const char* szCell : {row.strSound.empty() ? "by chance" : row.strSound.c_str(),
                                   row.placement ? vecPlacements[*row.placement].strName.c_str() : "",
                                   row.strTime.c_str(), row.strLevel.c_str()})
        {
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(szCell);
        }
        ImGui::PopStyleColor();
        ImGui::TableNextColumn();
        if (row.uSound != 0)
        {
            if (ImGui::SmallButton("Stop"))
            {
                m_sounds.Stop(row.uSound);
            }
            ImGui::SetItemTooltip("Ends this sound; a sequence or conversation goes on with the next one");
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void CDebugOverlay::DrawTriggerState(const CWorldViewer& world)
{
    const std::size_t uSelected = world.GetSelectedPlacement().value_or(0);
    const std::vector<SPlacementRow>& vecRows = world.GetPlacementRows();
    if (uSelected >= vecRows.size() || !toolkit::IsTriggerClass(vecRows[uSelected].strClass))
    {
        return;
    }
    if (const std::optional<CWorldViewer::SEdge> edge = world.GetSelectedEdge())
    {
        ImGui::TextColored(edge->bInside ? ui::palette::SOUND : ui::palette::TEXT_MUTED,
                           "%s is %s, %.2f m from the edge", edge->bWholeBody ? "The body of the player" : "The player",
                           edge->bInside ? "inside" : "outside", edge->flDistance);
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::TEXT_MUTED);
    const std::vector<SWatchedTrigger>& vecTriggers = m_levelTriggers.GetStates().GetTriggers();
    const auto trigger = std::ranges::find(vecTriggers, uSelected, &SWatchedTrigger::uPlacement);
    if (trigger == vecTriggers.end())
    {
        ImGui::TextWrapped("Waits for something that is not checked yet");
    }
    else
    {
        const auto uTrigger = static_cast<std::size_t>(std::distance(vecTriggers.begin(), trigger));
        const STriggerState& state = m_levelTriggers.GetStates().GetStates()[uTrigger];
        ImGui::TextWrapped("%s%s", DescribeTriggerState(trigger->rule, state).c_str(),
                           m_levelTriggers.IsEnabled() ? "" : " (triggers are switched off)");
    }
    ImGui::PopStyleColor();
}

void CDebugOverlay::DrawTriggerSounds(const CWorldViewer& world)
{
    const std::size_t uSelected = world.GetSelectedPlacement().value_or(0);
    const toolkit::SLevelTriggers& triggers = world.GetTriggers();
    const auto it = triggers.byPlacement.find(uSelected);
    if (it == triggers.byPlacement.end() || world.GetStructure() == nullptr ||
        toolkit::FindSoundActions(world.GetStructure()->table, triggers.vecTriggers[it->second]).empty())
    {
        return;
    }
    ImGui::SameLine();
    if (!m_triggerSounds.IsPlaying(uSelected))
    {
        if (ImGui::SmallButton("Play"))
        {
            m_triggerSounds.PlaySelected(world);
        }
        ImGui::SetItemTooltip("Plays the sounds of the trigger as if it fired");
        return;
    }
    const std::optional<float> volume = m_triggerSounds.GetVolume(uSelected);
    if (ImGui::SmallButton("Stop"))
    {
        m_triggerSounds.Stop(uSelected);
    }
    ImGui::SameLine();
    if (volume)
    {
        ImGui::TextColored(ui::palette::SOUND, "Playing, %.0f %% of its volume here", *volume * 100.0F);
    }
    else
    {
        ImGui::TextColored(ui::palette::SOUND, "Playing");
    }
}

void CDebugOverlay::DrawSelection(CWorldViewer* pWorld)
{
    PlaceNextWindow(1.0F, 0.0F);
    ImGui::SetNextWindowSize(ImVec2(ImGui::GetFontSize() * SELECTION_WIDTH, ImGui::GetIO().DisplaySize.y * LIST_HEIGHT),
                             ImGuiCond_FirstUseEver);
    const bool bShown = ImGui::Begin("Selected", &m_bSelection);
    if (bShown && pWorld == nullptr)
    {
        DrawNoLevel();
    }
    else if (bShown && !pWorld->GetSelectedPlacement())
    {
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Nothing is selected, click an object in the level");
    }
    else if (bShown)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::AMBER);
        ImGui::TextWrapped("%s", pWorld->GetSelectedLine().c_str());
        ImGui::PopStyleColor();
        DrawTriggerState(*pWorld);
        if (ImGui::SmallButton("Fly There"))
        {
            pWorld->FlyToSelection();
        }
        DrawTriggerSounds(*pWorld);
        if (const toolkit::SEntryDetails* pDetails = pWorld->GetSelectedDetails(); pDetails != nullptr)
        {
            // Of the links the engine follows only those to placements: it
            // selects the placement and flies there.
            const ui::SDetailsLink link = m_detailsView.Draw(*pDetails, std::nullopt, ui::ELinks::PLACEMENTS);
            if (link.placement)
            {
                pWorld->SelectPlacement(*link.placement);
                pWorld->FlyToSelection();
            }
        }
    }
    ImGui::End();
}

} // namespace amber
