/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    options_window.cpp
 * Purpose: The Options window of the explorer, see options_window.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "options_window.hpp"

#include "core/log.hpp"
#include "platform/sound_player.hpp"
#include "ui/hardware_view.hpp"
#include "ui/theme.hpp"

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <utility>

namespace amber::explorer
{

namespace
{

constexpr const char* OPTIONS_POPUP = "Options";
constexpr ImVec2 START_SIZE(640.0F, 420.0F);
constexpr ImVec2 MIN_SIZE(480.0F, 300.0F);
constexpr float CATEGORY_WIDTH = 140.0F;
constexpr float BUTTON_WIDTH = 90.0F;

struct SCategoryName
{
    const char* szName;
    const char* szTitle;
};

// In the order of the enumeration.
constexpr std::array<SCategoryName, 5> CATEGORIES = {{
    {"General", "General"},
    {"Audio", "Audio"},
    {"Colors", "Colors"},
    {"Camera", "Camera"},
    {"System", "Graphics card and computer"},
}};

constexpr const char* DEFAULT_OUTPUT = "System default";
constexpr float PERCENT = 100.0F;

// A color 0xRRGGBB with a color picker; returns true if it changed.
bool ColorSetting(const char* szLabel, std::uint32_t& uColor)
{
    constexpr float MAX_CHANNEL = 255.0F;
    std::array<float, 3> channels = {static_cast<float>((uColor >> 16U) & 0xFFU) / MAX_CHANNEL,
                                     static_cast<float>((uColor >> 8U) & 0xFFU) / MAX_CHANNEL,
                                     static_cast<float>(uColor & 0xFFU) / MAX_CHANNEL};
    if (!ImGui::ColorEdit3(szLabel, channels.data(), ImGuiColorEditFlags_DisplayHex))
    {
        return false;
    }
    const auto Channel = [](float flValue)
    { return static_cast<std::uint32_t>(std::lround(std::clamp(flValue, 0.0F, 1.0F) * MAX_CHANNEL)); };
    uColor = (Channel(channels[0]) << 16U) | (Channel(channels[1]) << 8U) | Channel(channels[2]);
    return true;
}

// A grey explanation under a setting.
void Explanation(const char* szText)
{
    ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::TEXT_MUTED);
    ImGui::TextWrapped("%s", szText);
    ImGui::PopStyleColor();
    ImGui::Spacing();
}

} // namespace

void COptionsWindow::Open(const CConfig& config, const CRenderContext& renderContext)
{
    m_pRenderContext = &renderContext;
    m_strOriginalDataPath = config.GetGameDataPath();
    m_originalExplorer = config.GetExplorer();
    CopyDataPath(m_strOriginalDataPath);
    m_vecOutputs = ListSoundOutputs();
    m_bOpenRequested = true;
    LogDebug("Options window opened");
}

bool COptionsWindow::Draw(CConfig& config, SDL_Window* pWindow)
{
    if (m_bOpenRequested)
    {
        ImGui::OpenPopup(OPTIONS_POPUP);
        m_bOpenRequested = false;
        m_bShown = true;
    }

    ImGui::SetNextWindowSize(START_SIZE, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(MIN_SIZE, ImVec2(FLT_MAX, FLT_MAX));
    bool bOpen = true;
    if (!ImGui::BeginPopupModal(OPTIONS_POPUP, &bOpen))
    {
        // Closed by its close button: like Cancel.
        if (m_bShown)
        {
            m_bShown = false;
            Revert(config);
            LogDebug("Options closed, changes reverted");
            return true;
        }
        return false;
    }

    bool bChanged = TakeChosenFolder(config);
    const float flButtonsHeight = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
    if (ImGui::BeginChild("categories", ImVec2(CATEGORY_WIDTH, -flButtonsHeight), ImGuiChildFlags_Borders))
    {
        for (std::size_t i = 0; i < CATEGORIES.size(); ++i)
        {
            const auto eCategory = static_cast<ECategory>(i);
            if (ImGui::Selectable(CATEGORIES[i].szName, m_eCategory == eCategory))
            {
                m_eCategory = eCategory;
            }
        }
    }
    ImGui::EndChild();
    ImGui::SameLine();
    if (ImGui::BeginChild("category", ImVec2(0.0F, -flButtonsHeight), ImGuiChildFlags_Borders))
    {
        ImGui::TextColored(ui::palette::AMBER, "%s", CATEGORIES[static_cast<std::size_t>(m_eCategory)].szTitle);
        ImGui::Separator();
        // Only the settings scroll, the title stays.
        if (ImGui::BeginChild("settings"))
        {
            bChanged |= DrawCategory(config, pWindow);
        }
        ImGui::EndChild();
    }
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::BeginDisabled(m_eCategory == ECategory::SYSTEM);
    if (ImGui::Button("Defaults", ImVec2(BUTTON_WIDTH, 0.0F)))
    {
        bChanged |= ResetCategory(config);
    }
    ImGui::SetItemTooltip("Sets the settings of this category to their defaults.");
    ImGui::EndDisabled();
    const ImGuiStyle& style = ImGui::GetStyle();
    ImGui::SameLine(std::max(0.0F, ImGui::GetContentRegionMax().x - (2.0F * BUTTON_WIDTH) - style.ItemSpacing.x));
    if (ImGui::Button("OK", ImVec2(BUTTON_WIDTH, 0.0F)))
    {
        config.Save();
        m_bShown = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(BUTTON_WIDTH, 0.0F)) ||
        (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive()))
    {
        Revert(config);
        bChanged = true;
        m_bShown = false;
        LogDebug("Options cancelled, changes reverted");
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
    return bChanged;
}

bool COptionsWindow::DrawCategory(CConfig& config, SDL_Window* pWindow)
{
    switch (m_eCategory)
    {
        case ECategory::GENERAL:
            return DrawGeneral(config, pWindow);
        case ECategory::AUDIO:
            return DrawAudio(config);
        case ECategory::COLORS:
            return DrawColors(config);
        case ECategory::CAMERA:
            return DrawCamera(config);
        case ECategory::SYSTEM:
            if (m_pRenderContext != nullptr)
            {
                Explanation("Please add this list to a report of a problem.");
                ui::DrawHardware(ui::DescribeHardware(*m_pRenderContext));
            }
            return false;
    }
    return false;
}

bool COptionsWindow::DrawGeneral(CConfig& config, SDL_Window* pWindow)
{
    bool bChanged = false;
    ImGui::TextUnformatted("Game data folder");
    const float flBrowseWidth = ImGui::CalcTextSize("Browse...").x + (2.0F * ImGui::GetStyle().FramePadding.x);
    ImGui::SetNextItemWidth(-(flBrowseWidth + ImGui::GetStyle().ItemSpacing.x));
    if (ImGui::InputTextWithHint("##data_path", "Not set", m_szDataPath.data(), m_szDataPath.size()))
    {
        config.SetGameDataPath(m_szDataPath.data());
        bChanged = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("Browse..."))
    {
        const std::string& strStart = config.GetGameDataPath();
        SDL_ShowOpenFolderDialog(&COptionsWindow::OnFolderChosen, this, pWindow,
                                 strStart.empty() ? nullptr : strStart.c_str(), false);
    }
    Explanation("The folder of the original game. Open starts there, and Amber Render reads the game from it.");

    SExplorerSettings settings = config.GetExplorer();
    if constexpr (DEBUG_BUILD)
    {
        // Always on, shown as such.
        bool bAlways = true;
        ImGui::BeginDisabled();
        ImGui::Checkbox("Debug messages", &bAlways);
        ImGui::EndDisabled();
        Explanation("Details for finding faults in the Log panel and the log file. Always on in debug builds.");
    }
    else
    {
        if (ImGui::Checkbox("Debug messages", &settings.bDebugMessages))
        {
            config.SetExplorer(settings);
            bChanged = true;
        }
        Explanation("Details for finding faults in the Log panel and the log file.");
    }

    ImGui::Spacing();
    if (ImGui::Checkbox("Load in the background", &settings.bBackgroundLoading))
    {
        config.SetExplorer(settings);
        bChanged = true;
    }
    Explanation("Only the level file is read behind the loading dialog. The placements, textures and the level view "
                "follow in the background; the status bar shows how far they are and can cancel them. Applies to "
                "the next file you open.");
    return bChanged;
}

bool COptionsWindow::DrawAudio(CConfig& config)
{
    SExplorerSettings settings = config.GetExplorer();
    bool bChanged = false;
    const std::string& strCurrent = settings.strAudioDevice;
    const bool bConnected = strCurrent.empty() || std::ranges::find(m_vecOutputs, strCurrent) != m_vecOutputs.end();
    const std::string strPreview =
        strCurrent.empty() ? DEFAULT_OUTPUT : (bConnected ? strCurrent : strCurrent + " (not connected)");
    ImGui::TextUnformatted("Output");
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##output", strPreview.c_str()))
    {
        if (ImGui::Selectable(DEFAULT_OUTPUT, strCurrent.empty()))
        {
            settings.strAudioDevice.clear();
            bChanged = true;
        }
        for (const std::string& strName : m_vecOutputs)
        {
            if (ImGui::Selectable(strName.c_str(), strName == strCurrent))
            {
                settings.strAudioDevice = strName;
                bChanged = true;
            }
        }
        ImGui::EndCombo();
    }
    Explanation(bConnected ? "Where the sounds play. System default follows the output the system chooses."
                           : "This output is not connected; the sounds play at the default of the system.");

    ImGui::TextUnformatted("Volume");
    float flPercent = settings.flVolume * PERCENT;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderFloat("##volume", &flPercent, 0.0F, PERCENT, "%.0f %%", ImGuiSliderFlags_AlwaysClamp))
    {
        settings.flVolume = flPercent / PERCENT;
        bChanged = true;
    }
    Explanation("The volume of the sounds in the Sounds panel.");

    if (bChanged)
    {
        config.SetExplorer(settings);
    }
    return bChanged;
}

bool COptionsWindow::DrawColors(CConfig& config)
{
    SExplorerSettings settings = config.GetExplorer();
    bool bChanged = ColorSetting("Hidden objects", settings.uHiddenColor);
    Explanation("Objects the game does not draw, like volumes and bodies for collisions, when H shows them.");
    bChanged |= ColorSetting("Triggers", settings.uTriggerColor);
    Explanation("The volumes of triggers, when T shows them.");
    bChanged |= ColorSetting("Selection", settings.uSelectionColor);
    Explanation("The see-through copy over the selected object in the Level panel.");
    bChanged |= ColorSetting("Trigger links", settings.uTriggerLinkColor);
    Explanation("The lines from a selected trigger to the objects it names, and to it from the triggers naming it.");
    bChanged |= ColorSetting("Sound symbols", settings.uSoundColor);
    Explanation("The loudspeakers at the triggers that play sounds in the Level panel.");
    if (bChanged)
    {
        config.SetExplorer(settings);
    }
    return bChanged;
}

bool COptionsWindow::DrawCamera(CConfig& config)
{
    using Limits = SExplorerSettings;
    SExplorerSettings settings = config.GetExplorer();
    bool bChanged = false;
    ImGui::TextUnformatted("Mouse speed");
    ImGui::SetNextItemWidth(-FLT_MIN);
    bChanged |= ImGui::SliderFloat("##mouse_factor", &settings.flMouseFactor, Limits::MIN_MOUSE_FACTOR,
                                   Limits::MAX_MOUSE_FACTOR, "%.2fx",
                                   ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
    Explanation("How fast dragging turns the camera in the Level and Model panels; 1 is the usual speed.");
    bChanged |= ImGui::Checkbox("Invert mouse Y", &settings.bInvertMouseY);
    Explanation("Dragging up looks down, like in some flight games.");

    ImGui::TextUnformatted("Fly speed");
    ImGui::SetNextItemWidth(-FLT_MIN);
    bChanged |= ImGui::SliderFloat("##fly_speed", &settings.flFlySpeed, Limits::MIN_FLY_SPEED, Limits::MAX_FLY_SPEED,
                                   "%.0f m/s", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
    Explanation("How fast W, A, S, D, Q and E fly through the Level panel. Shift flies eight times as fast.");

    ImGui::TextUnformatted("Field of view");
    ImGui::SetNextItemWidth(-FLT_MIN);
    bChanged |= ImGui::SliderFloat("##field_of_view", &settings.flFieldOfView, Limits::MIN_FIELD_OF_VIEW,
                                   Limits::MAX_FIELD_OF_VIEW, "%.0f degrees", ImGuiSliderFlags_AlwaysClamp);
    Explanation("How much of the level the Level panel shows from top to bottom. The Model panel fits the model "
                "into the picture by itself.");
    if (bChanged)
    {
        config.SetExplorer(settings);
    }
    return bChanged;
}

bool COptionsWindow::ResetCategory(CConfig& config)
{
    const SExplorerSettings defaults;
    SExplorerSettings settings = config.GetExplorer();
    switch (m_eCategory)
    {
        case ECategory::GENERAL:
            config.SetGameDataPath({});
            CopyDataPath({});
            settings.bDebugMessages = defaults.bDebugMessages;
            settings.bBackgroundLoading = defaults.bBackgroundLoading;
            break;
        case ECategory::AUDIO:
            settings.strAudioDevice = defaults.strAudioDevice;
            settings.flVolume = defaults.flVolume;
            break;
        case ECategory::COLORS:
            settings.uHiddenColor = defaults.uHiddenColor;
            settings.uTriggerColor = defaults.uTriggerColor;
            settings.uSelectionColor = defaults.uSelectionColor;
            settings.uTriggerLinkColor = defaults.uTriggerLinkColor;
            settings.uSoundColor = defaults.uSoundColor;
            break;
        case ECategory::CAMERA:
            settings.flMouseFactor = defaults.flMouseFactor;
            settings.bInvertMouseY = defaults.bInvertMouseY;
            settings.flFlySpeed = defaults.flFlySpeed;
            settings.flFieldOfView = defaults.flFieldOfView;
            break;
        case ECategory::SYSTEM:
            return false;
    }
    config.SetExplorer(settings);
    LogDebug("Options: defaults of {}", CATEGORIES[static_cast<std::size_t>(m_eCategory)].szName);
    return true;
}

bool COptionsWindow::TakeChosenFolder(CConfig& config)
{
    std::optional<std::string> folder;
    {
        const std::lock_guard<std::mutex> lock(m_folderMutex);
        folder = std::exchange(m_chosenFolder, std::nullopt);
    }
    if (!folder)
    {
        return false;
    }
    config.SetGameDataPath(*folder);
    CopyDataPath(*folder);
    return true;
}

void COptionsWindow::Revert(CConfig& config) const
{
    config.SetGameDataPath(m_strOriginalDataPath);
    config.SetExplorer(m_originalExplorer);
}

void COptionsWindow::CopyDataPath(const std::string& strPath)
{
    m_szDataPath.fill('\0');
    if (strPath.size() >= m_szDataPath.size())
    {
        LogWarning("Game data folder '{}' is too long for the Options window", strPath);
        return;
    }
    std::memcpy(m_szDataPath.data(), strPath.data(), strPath.size());
}

void SDLCALL COptionsWindow::OnFolderChosen(void* pUserData, const char* const* pFiles, int /*iFilter*/)
{
    auto* pWindow = static_cast<COptionsWindow*>(pUserData);
    if (pFiles == nullptr)
    {
        LogError("Folder dialog failed: {}", SDL_GetError());
        return;
    }
    // An empty list means the dialog was cancelled.
    if (pFiles[0] == nullptr)
    {
        LogDebug("Folder dialog cancelled");
        return;
    }
    LogDebug("Folder dialog chose '{}'", pFiles[0]);
    const std::lock_guard<std::mutex> lock(pWindow->m_folderMutex);
    pWindow->m_chosenFolder = pFiles[0];
}

} // namespace amber::explorer
