/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    options_window.hpp
 * Purpose: The Options window of the explorer: the settings by category,
 *          changed at once, saved with OK and reverted with Cancel.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/config.hpp"

#include <SDL3/SDL_video.h>

#include <array>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace amber::explorer
{

class COptionsWindow
{
public:
    // Opens the window in the next Draw. Cancel goes back to the settings
    // config has now.
    void Open(const CConfig& config);

    // Draws the window while it is open. Changes config at once, saves it
    // with OK and restores it with Cancel. Returns true if a setting changed
    // in this frame, so that the caller applies the settings.
    bool Draw(CConfig& config, SDL_Window* pWindow);

private:
    enum class ECategory
    {
        GENERAL,
        AUDIO,
        COLORS,
        CAMERA,
    };

    // Each returns true if a setting changed.
    bool DrawCategory(CConfig& config, SDL_Window* pWindow);
    bool DrawGeneral(CConfig& config, SDL_Window* pWindow);
    bool DrawAudio(CConfig& config, SDL_Window* pWindow);
    // The list of the archives that are loaded with a level.
    bool DrawSoundArchives(std::vector<std::string>& vecArchives, SDL_Window* pWindow);
    bool DrawColors(CConfig& config);
    bool DrawCamera(CConfig& config);
    bool ResetCategory(CConfig& config);
    bool TakeChosenFolder(CConfig& config);
    bool TakeChosenArchives(CConfig& config);
    void Revert(CConfig& config) const;
    void CopyDataPath(const std::string& strPath);

    static void SDLCALL OnFolderChosen(void* pUserData, const char* const* pFiles, int iFilter);
    static void SDLCALL OnArchivesChosen(void* pUserData, const char* const* pFiles, int iFilter);

    bool m_bOpenRequested = false;
    // The popup is open; it may also be closed by its close button.
    bool m_bShown = false;
    ECategory m_eCategory = ECategory::GENERAL;
    // The settings when the window opened.
    std::string m_strOriginalDataPath;
    SExplorerSettings m_originalExplorer;
    std::array<char, 1024> m_szDataPath{};
    // The sound outputs when the window opened.
    std::vector<std::string> m_vecOutputs;

    // The file dialogs answer on another thread.
    std::mutex m_chosenMutex;
    std::optional<std::string> m_chosenFolder;
    std::vector<std::string> m_vecChosenArchives;
};

} // namespace amber::explorer
