/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    config.hpp
 * Purpose: User settings stored as TOML. Hides the TOML library from the rest
 *          of the engine. New settings are added when a feature needs them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <string>

namespace amber
{

class CConfig
{
public:
    // Reads the file at strPath (UTF-8). A missing file is created with the
    // default settings. Returns false if the file could not be read, parsed or
    // created; the object then keeps the defaults. Single invalid values are
    // reported and replaced by their default without failing the load.
    bool Load(const std::string& strPath);

    // Folder of the player's original game installation, empty if not set.
    const std::string& GetGameDataPath() const
    {
        return m_strGameDataPath;
    }

    int GetWindowWidth() const
    {
        return m_iWindowWidth;
    }

    int GetWindowHeight() const
    {
        return m_iWindowHeight;
    }

    bool IsFullscreen() const
    {
        return m_bFullscreen;
    }

    bool IsVSyncEnabled() const
    {
        return m_bVSync;
    }

private:
    std::string m_strGameDataPath;
    int m_iWindowWidth = 1280;
    int m_iWindowHeight = 720;
    bool m_bFullscreen = false;
    bool m_bVSync = true;
};

} // namespace amber
