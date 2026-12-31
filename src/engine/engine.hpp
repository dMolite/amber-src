/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    engine.hpp
 * Purpose: Owns the engine subsystems and runs the main loop with a fixed
 *          simulation step and free rendering.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "core/config.hpp"
#include "core/console.hpp"
#include "core/frame_statistics.hpp"
#include "core/frame_timer.hpp"
#include "engine/debug_overlay.hpp"
#include "engine/level_sounds.hpp"
#include "engine/level_triggers.hpp"
#include "engine/trigger_sounds.hpp"
#include "engine/trigger_texts.hpp"
#include "input/input.hpp"
#include "platform/platform.hpp"
#include "render/framebuffer.hpp"
#include "render/gpu_timer.hpp"
#include "render/render_context.hpp"
#include "render/scene_renderer.hpp"
#include "render/texture.hpp"
#include "render/view_settings.hpp"
#include "ui/console_view.hpp"
#include "ui/imgui_layer.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

class CApplication;
class CMeasureRun;
struct SWorkTimes;
class CModelViewer;
class CWorldViewer;

// What a viewer should show. Without a file the viewers stay off.
struct SViewOptions
{
    std::string strFile;
    std::string strObject;
    // The whole level instead of single models.
    bool bWorld = false;
    // Measures these level files one after the other instead, see CMeasureRun.
    bool bMeasure = false;
    std::vector<std::string> vecMeasureLevels;
};

class CEngine
{
public:
    // application must outlive the engine and have a log history, which the
    // console shows. strVersion is shown in the overlay.
    CEngine(CApplication& application, std::string strVersion, SViewOptions viewOptions = {});
    ~CEngine();

    CEngine(const CEngine&) = delete;
    CEngine& operator=(const CEngine&) = delete;

    // Initializes everything and runs until the user quits. Returns the exit
    // code of the program.
    int Run();

private:
    // Frees the level or model shown and opens the level at strFile (UTF-8);
    // the camera starts at strObject, see CWorldViewer::Load. Without a level
    // it returns false, and the reason is in the log.
    bool OpenLevel(const std::string& strFile, const std::string& strObject);
    bool Initialize();
    void ProcessEvents();
    // Once per frame: the listener goes with the camera of the level, and the
    // triggers around it fire.
    void UpdateLevel(double dFrameSeconds);
    void Update();
    void Render(double dAlpha);
    // Adds the times of the graphics card that are ready by now.
    void CollectGpuTimes();
    // After each drawn frame of a measuring run: hands the frame to the run,
    // loads the next level, switches V-Sync and turns the camera as it says.
    // Returns false once the run is done.
    bool StepMeasuring(double dFrameSeconds, const SWorkTimes& work);
    // Writes the table of the measuring run into the folder of the logs.
    void WriteMeasureTable() const;
    // Draws the model or level viewer into the window and returns what it drew.
    SDrawCounts RenderViewers(int iWidth, int iHeight, double dAlpha);
    // The name of what is shown, in the title bar.
    void UpdateTitle();
    // Once a second sums up the times of the frames since then, for the log
    // and the overlay.
    void LogStatistics(double dFrameSeconds);
    // False for an event the open overlay or console takes for itself, so that
    // typing or clicking in their windows does not move the camera.
    bool IsForGame(const SDL_Event& event) const;
    // Whether the overlay, the console or a hint is open and gets the events.
    bool IsUiOpen() const
    {
        return m_bOverlay || m_consoleView.IsOpen() || m_strHint;
    }
    // The commands and variables of the console that belong to the engine, see
    // engine_commands.cpp.
    void AddConsoleCommands();
    void AddProgramCommands();
    void AddViewVariables();
    void AddSoundVariables();
    void AddLevelCommands();
    void AddSoundCommands();
    // Adds a command that works on the level shown and refuses without one.
    void AddLevelCommand(std::string strUsage, std::string strHelp,
                         std::function<void(CWorldViewer&, ConsoleArguments)> run, CConsole::Suggest suggest = {});
    // Takes over what [viewer] in the config says. Only after the variables are
    // added, whose defaults are the values they have then.
    void ApplySettings();
    // Writes the settings that are kept into the config and its file.
    void SaveSettings();
    // In the console and in the log file.
    void ShowDebugMessages(bool bShow);
    void ListLevels() const;
    // The sound outputs of the system and the one in use.
    void ListOutputs() const;
    void ShowStatistics() const;
    // Opens or closes the developer console, which takes the keyboard and frees
    // the mouse while it is open. Stays closed while measuring.
    void SetConsole(bool bOpen);
    // Opens or closes the debug overlay; while it is open the mouse is free.
    void SetOverlay(bool bOpen);
    // Shows the hint that the triggers of the level set last. Until it is closed
    // the level and all sound stand still, and the mouse is free.
    void OpenHint();
    void CloseHint();
    // The same with the click of the menus, for when the user closes it.
    void ConfirmHint();
    // Whether the loudspeakers at the triggers are drawn: with the triggers,
    // for developers.
    bool AreSoundsShown();
    // Selects what lies under the mouse in the level and shows it.
    void SelectAtMouse();

    // The members are destroyed in reverse order, so whatever needs SDL, the
    // window or the OpenGL context comes after them and goes first.
    CConfig& m_config;
    // Where Dear ImGui keeps the places of the windows.
    std::string m_strLayoutFile;
    // SDL and the window; first, so that it goes last.
    CPlatform m_platform;
    // After the platform, so that it goes before the window.
    CRenderContext m_renderContext;
    // Of the level open; after the platform, so that they go before the sound
    // output.
    CLevelSounds m_sounds{m_platform.GetAudio()};
    CTriggerSounds m_triggerSounds{m_sounds};
    CTriggerTexts m_triggerTexts;
    CLevelTriggers m_levelTriggers{m_platform.GetAudio(), m_sounds, m_triggerSounds, m_triggerTexts};
    // Closes the gamepads before SDL stops.
    CInput m_input;
    CFrameTimer m_frameTimer;
    std::string m_strVersion;
    SViewOptions m_viewOptions;
    // Kept when another level is opened; the keys of the viewers, the overlay
    // and the console change them.
    SViewSettings m_viewSettings;
    SCameraSettings m_cameraSettings;
    SSoundSettings m_soundSettings;
    // A level the console asked for. The window stands still while it loads, so
    // it is opened only after a few more pictures, which show the console
    // scrolled to the line that says so.
    std::string m_strLevelToOpen;
    int m_iPicturesBeforeOpening = 0;
    // At most one of the two exists. Both hold OpenGL objects.
    std::unique_ptr<CModelViewer> m_upViewer;
    std::unique_ptr<CWorldViewer> m_upWorld;
    // The viewers draw into this picture, which is then copied into the window.
    CFramebuffer m_framebuffer;
    // The time the graphics card spends on the viewers and on the overlay.
    CGpuTimer m_worldGpuTimer{"world"};
    CGpuTimer m_overlayGpuTimer{"overlay"};
    bool m_bRunning = false;
    // Of the last whole second and the last frame, for the overlay and the
    // console.
    SFrameReport m_report;
    ui::CImGuiLayer m_imgui;
    // The loudspeaker at the triggers with sounds.
    CTexture m_soundPicture;
    // Switched with F12.
    CDebugOverlay m_debugOverlay;
    bool m_bOverlay = false;
    // The frame rate is shown without the overlay too, but not while measuring.
    bool m_bShowFps = false;
    bool m_bShowLocation = false;
    CConsole m_console;
    ui::CConsoleView m_consoleView;
    // The mouse was captured when the console opened.
    bool m_bCaptureAfterConsole = false;
    // The text of the hint shown.
    std::optional<std::string> m_strHint;
    std::string m_strLevelPath;
    bool m_bCaptureAfterHint = false;
    // While the overlay is open, dragging in the scene turns the camera; a
    // press that hardly moves selects instead.
    bool m_bDragging = false;
    float m_flDragDistance = 0.0F;

    double m_dStatisticsSeconds = 0.0;
    int m_iFrameCount = 0;
    int m_iTickCount = 0;
    // Of every drawn frame the time from the start of the previous one, and
    // the times the processor worked on it (see SWorkTimes).
    CFrameStatistics m_frameTimes;
    CFrameStatistics m_updateTimes;
    CFrameStatistics m_renderTimes;
    CFrameStatistics m_worldGpuTimes;
    CFrameStatistics m_overlayGpuTimes;
    std::string m_strTitle;
    // Only while measuring; the yaw the camera of the level started with.
    std::unique_ptr<CMeasureRun> m_upMeasure;
    float m_flMeasureStartYaw = 0.0F;
};

} // namespace amber
