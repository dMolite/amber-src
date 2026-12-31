/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    config.hpp
 * Purpose: User settings stored as TOML, with a file for each program. Hides
 *          the TOML library from the rest of the engine. New settings are added
 *          when a feature needs them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace amber
{

// The programs with settings of their own.
enum class EProgram
{
    ENGINE,
    EXPLORER
};

// The name of its file, "amber.toml" or "amber_explorer.toml".
const char* GetConfigFileName(EProgram eProgram);

// How the user wants to steer the camera of a level.
struct SCameraSettings
{
    static constexpr float MIN_MOUSE_FACTOR = 0.1F;
    static constexpr float MAX_MOUSE_FACTOR = 10.0F;
    static constexpr float MIN_FLY_SPEED = 1.0F;
    static constexpr float MAX_FLY_SPEED = 500.0F;
    static constexpr float MIN_FIELD_OF_VIEW = 20.0F;
    static constexpr float MAX_FIELD_OF_VIEW = 120.0F;

    // Times the usual turn of the camera per pixel the mouse moves.
    float flMouseFactor = 1.0F;
    // Moving the mouse up looks down.
    bool bInvertMouseY = false;
    // Meters per second of the flying camera.
    float flFlySpeed = 15.0F;
    // The vertical field of view, in degrees.
    float flFieldOfView = 57.3F;

    bool operator==(const SCameraSettings&) const = default;
};

// The settings of the viewer in the engine, in the section [viewer]. The
// developer console changes them.
struct SViewerSettings
{
    // Debug messages are logged in every build, not only in debug builds.
    bool bDebugMessages = false;
    // The frame rate is shown at the top right, also without the debug bar.
    bool bShowFps = false;
    // Below it, where the camera is in the level.
    bool bShowLocation = false;
    SCameraSettings camera;

    bool operator==(const SViewerSettings&) const = default;
};

// The sound of the engine, in the section [sound]. The developer console
// changes it.
struct SSoundSettings
{
    // The name of the output as the system gives it; empty for the default
    // output of the system.
    std::string strOutput;
    // From 0 to 1.
    float flVolume = 1.0F;
    // See CAudioDevice::SetOriginalPanning.
    bool bOriginalPanning = true;
    // See CTriggerSounds::SetOriginalCutoff.
    bool bOriginalCutoff = true;
    // See CAudioDevice::SetReverbEnabled.
    bool bReverb = true;
    // Speech is also shown as text.
    bool bSubtitles = true;

    bool operator==(const SSoundSettings&) const = default;
};

// The settings of the explorer, in the section [explorer]. Colors are
// 0xRRGGBB and written as "#RRGGBB".
struct SExplorerSettings
{
    // Debug messages are logged in every build, not only in debug builds.
    bool bDebugMessages = false;
    // Only the level file is read with the loading dialog; the rest loads
    // while the explorer can be used.
    bool bBackgroundLoading = false;
    // The name of the sound output as the system gives it; empty for the
    // default output of the system.
    std::string strAudioDevice;
    // From 0 to 1.
    float flVolume = 1.0F;
    // UTF-8 paths of the audio archives loaded with a level; empty for all in
    // the folder of the level.
    std::vector<std::string> vecSoundArchives;
    std::uint32_t uHiddenColor = 0x40D9FF;
    std::uint32_t uTriggerColor = 0xF24DD9;
    std::uint32_t uSelectionColor = 0xFFA826;
    std::uint32_t uTriggerLinkColor = 0xF24DD9;
    // The symbols of the triggers that play sounds.
    std::uint32_t uSoundColor = 0xB4E65A;
    // Of the Level panel; the mouse counts for the Model panel too.
    SCameraSettings camera;

    bool operator==(const SExplorerSettings&) const = default;
};

class CConfig
{
public:
    // Both programs have the settings of the game folder and the window, only
    // the engine those of [viewer] and [sound] and only the explorer those of
    // [explorer].
    explicit CConfig(EProgram eProgram = EProgram::ENGINE) : m_eProgram(eProgram)
    {
    }

    // Reads the file at strPath (UTF-8). A missing file is created with the
    // default settings and the game folder from the file of the other program
    // at strOtherPath, if there is one. Returns false if the file could not be
    // read, parsed or created; the first two leave the defaults. Single invalid
    // values are reported and replaced by their default without failing the
    // load. Remembers strPath for Save either way.
    bool Load(const std::string& strPath, const std::string& strOtherPath = {});

    // Writes all settings to the file of Load, without comments; the example
    // file of the program explains them. Comments of one's own are lost.
    // Returns false and logs the reason if it cannot be written.
    bool Save() const;

    // Folder of the player's original game installation, empty if not set.
    const std::string& GetGameDataPath() const
    {
        return m_strGameDataPath;
    }

    // The program of the game (.exe), whose texts are read, empty if it is to be
    // looked for beside the levels. Only Amber Render has it.
    const std::string& GetGameProgramPath() const
    {
        return m_strGameProgramPath;
    }

    void SetGameDataPath(std::string strPath)
    {
        m_strGameDataPath = std::move(strPath);
    }

    const SViewerSettings& GetViewer() const
    {
        return m_viewer;
    }

    void SetViewer(const SViewerSettings& settings)
    {
        m_viewer = settings;
    }

    const SSoundSettings& GetSound() const
    {
        return m_sound;
    }

    void SetSound(const SSoundSettings& settings)
    {
        m_sound = settings;
    }

    const SExplorerSettings& GetExplorer() const
    {
        return m_explorer;
    }

    void SetExplorer(const SExplorerSettings& settings)
    {
        m_explorer = settings;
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

    void SetVSync(bool bVSync)
    {
        m_bVSync = bVSync;
    }

private:
    // The whole file with the current values.
    std::string ToText() const;
    // Takes over the settings of a file. Returns false and logs the reason if
    // it cannot be read.
    bool Read(const std::string& strPath, bool bGameFolderOnly);

    EProgram m_eProgram;
    std::string m_strPath;
    std::string m_strGameDataPath;
    std::string m_strGameProgramPath;
    int m_iWindowWidth = 1280;
    int m_iWindowHeight = 720;
    bool m_bFullscreen = false;
    bool m_bVSync = true;
    SViewerSettings m_viewer;
    SSoundSettings m_sound;
    SExplorerSettings m_explorer;
};

} // namespace amber
