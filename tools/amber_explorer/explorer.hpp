/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    explorer.hpp
 * Purpose: The Amber Explorer application: window, Dear ImGui and the frame
 *          loop. The panels of the explorer are drawn from here.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/config.hpp"
#include "entries_panel.hpp"
#include "formats/container.hpp"
#include "hex_panel.hpp"
#include "layout.hpp"
#include "log_panel.hpp"
#include "platform/window.hpp"
#include "properties_panel.hpp"
#include "render/texture.hpp"
#include "toolkit/recent_files.hpp"

#include <mutex>
#include <optional>
#include <string>

namespace amber::explorer
{

struct SMenuRequest;

class CExplorer
{
public:
    // strBaseDirectory is the folder for the layout file, with trailing
    // separator or empty for the working directory. logHistory receives the
    // log messages and is shown in the Log panel.
    CExplorer(const CConfig& config, std::string strBaseDirectory, CLogHistory& logHistory);
    ~CExplorer();

    CExplorer(const CExplorer&) = delete;
    CExplorer& operator=(const CExplorer&) = delete;
    CExplorer(CExplorer&&) = delete;
    CExplorer& operator=(CExplorer&&) = delete;

    // Runs until the window is closed. strStartFile (UTF-8, may be empty) is
    // opened first. Returns the exit code of the program.
    int Run(const std::string& strStartFile);

private:
    bool Initialize();
    void RegisterSettings();
    void Shutdown();
    void ProcessEvents();
    void DrawFrame();
    void DrawPanels();
    void DrawStartPanel();
    void DrawTestWindow();
    void HandleMenu(const SMenuRequest& request);

    // Shows the file dialog of the system; the choice arrives later through
    // OnFileChosen, possibly on another thread.
    void ShowOpenDialog();
    static void OnFileChosen(void* pUserData, const char* const* pFiles, int iFilter);
    void OpenChosenFile();

    void OpenLevel(const std::string& strPath);
    void CloseLevel();

    const CConfig& m_config;
    CWindow m_window;
    // Folder of the program, with trailing separator or empty.
    std::string m_strBaseDirectory;
    // Dear ImGui keeps the panel layout in this file; it must outlive the context.
    std::string m_strLayoutFile;
    // The picture on the Start panel; empty if it could not be loaded.
    CTexture m_startPicture;
    bool m_bSdlStarted = false;
    bool m_bImGuiStarted = false;
    bool m_bRunning = false;
    SPanelVisibility m_panels;
    // Whether the Hex panel was drawn in the last frame.
    bool m_bHexShown = false;
    CEntriesPanel m_entriesPanel;
    CHexPanel m_hexPanel;
    CPropertiesPanel m_propertiesPanel;
    CLogPanel m_logPanel;
    // Set by the View menu, the dock space builds the default layout again.
    bool m_bResetLayout = false;

    toolkit::CRecentFiles m_recentFiles;
    std::optional<formats::CContainer> m_level;
    // UTF-8 path of the open level, empty if none is open.
    std::string m_strLevelPath;

    // Filled by OnFileChosen, emptied by the frame loop.
    std::mutex m_chosenMutex;
    std::string m_strChosenFile;
};

} // namespace amber::explorer
