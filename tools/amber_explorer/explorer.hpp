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
#include "platform/window.hpp"

#include <string>

namespace amber::explorer
{

class CExplorer
{
public:
    // strBaseDirectory is the folder for the layout file, with trailing
    // separator or empty for the working directory.
    CExplorer(const CConfig& config, std::string strBaseDirectory);
    ~CExplorer();

    CExplorer(const CExplorer&) = delete;
    CExplorer& operator=(const CExplorer&) = delete;
    CExplorer(CExplorer&&) = delete;
    CExplorer& operator=(CExplorer&&) = delete;

    // Runs until the window is closed. Returns the exit code of the program.
    int Run();

private:
    bool Initialize();
    void Shutdown();
    void ProcessEvents();
    void DrawFrame();
    void DrawTestWindow();

    const CConfig& m_config;
    CWindow m_window;
    // Dear ImGui keeps the panel layout in this file; it must outlive the context.
    std::string m_strLayoutFile;
    bool m_bSdlStarted = false;
    bool m_bImGuiStarted = false;
    bool m_bRunning = false;
    bool m_bShowDemo = false;
};

} // namespace amber::explorer
