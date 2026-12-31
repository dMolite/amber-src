/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    engine_commands.cpp
 * Purpose: What the developer console can change and do in the engine: the
 *          variables of the view and the camera and the commands for levels.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/engine.hpp"

#include "core/log.hpp"
#include "formats/text.hpp"
#include "math/vector.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "ui/hardware_view.hpp"
#include "viewer/model_viewer.hpp"
#include "viewer/world_viewer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace amber
{

namespace
{

// See CEngine::m_strLevelToOpen; the console scrolls one picture late.
constexpr int PICTURES_BEFORE_OPENING = 3;

// The numbers typed, 0 for those left out; nothing if one of them is none.
std::optional<std::array<float, 5>> ReadNumbers(ConsoleArguments arguments)
{
    std::array<float, 5> numbers{};
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        if (!formats::ParseNumber(arguments[i], numbers.at(i)) || !std::isfinite(numbers.at(i)))
        {
            LogWarning("'{}' is no number", arguments[i]);
            return std::nullopt;
        }
    }
    return numbers;
}

// As typed again for setpos; angles in degrees, the yaw from -180 to 180.
void ShowPosition(const SFlyCamera& camera)
{
    const float flYaw = std::remainder(camera.flYaw / RADIANS_PER_DEGREE, 360.0F);
    LogInfo("setpos {:.2f} {:.2f} {:.2f} {:.1f} {:.1f}", camera.position.flX, camera.position.flY, camera.position.flZ,
            flYaw, camera.flPitch / RADIANS_PER_DEGREE);
}

void SetPosition(CWorldViewer& world, ConsoleArguments arguments)
{
    const auto numbers = ReadNumbers(arguments);
    if (!numbers)
    {
        return;
    }
    const auto [flX, flY, flZ, flYaw, flPitch] = *numbers;
    const SFlyCamera& camera = world.GetCamera();
    // Angles left out stay as they are.
    world.PlaceCamera({flX, flY, flZ}, arguments.size() > 3 ? flYaw * RADIANS_PER_DEGREE : camera.flYaw,
                      arguments.size() > 4 ? flPitch * RADIANS_PER_DEGREE : camera.flPitch);
    ShowPosition(world.GetCamera());
}

// The sounds that the triggers of the level name, in order, each once.
std::vector<std::string> ListTriggerSounds(const CWorldViewer& world)
{
    std::vector<std::string> vecNames;
    for (const toolkit::SLevelTrigger& trigger : world.GetTriggers().vecTriggers)
    {
        for (const toolkit::STriggerSound& sound : trigger.vecSounds)
        {
            vecNames.push_back(sound.strName);
        }
    }
    std::ranges::sort(vecNames, formats::LessIgnoringCase);
    const auto repeated = std::ranges::unique(vecNames, formats::EqualsIgnoringCase);
    vecNames.erase(repeated.begin(), repeated.end());
    return vecNames;
}

// Where the selected placement stands; nothing without one.
std::optional<SVector3> GetSelectedPosition(const CWorldViewer& world)
{
    const auto selected = world.GetSelectedPlacement();
    const toolkit::SLevelStructure* pStructure = world.GetStructure();
    if (!selected || pStructure == nullptr || *selected >= pStructure->vecPlacements.size())
    {
        return std::nullopt;
    }
    return pStructure->vecPlacements[*selected].placement.position;
}

// Selects the next placement of this name; false if there is none.
bool SelectByName(CWorldViewer& world, const std::string& strName)
{
    const auto match = FindPlacementRow(world.GetPlacementRows(), strName, world.GetSelectedPlacement());
    if (!match)
    {
        LogWarning("No placement is named '{}'", strName);
        return false;
    }
    world.SelectPlacement(match->uPlacement);
    if (match->uCount > 1)
    {
        LogInfo("  {} of {}, the same line again selects the next one", match->uNumber, match->uCount);
    }
    return true;
}

} // namespace

void CEngine::AddConsoleCommands()
{
    AddProgramCommands();
    AddViewVariables();
    AddSoundVariables();
    AddLevelCommands();
    AddSoundCommands();
}

void CEngine::AddProgramCommands()
{
    m_console.AddCommand("quit", "Ends the program", [this](ConsoleArguments) { m_bRunning = false; });
    m_console.AddCommand("version", "Shows the version of the program",
                         [this](ConsoleArguments) { LogInfo("Amber Render {}", m_strVersion); });
    m_console.AddCommand("clear", "Empties the console, but not the log file",
                         [this](ConsoleArguments) { m_consoleView.GetLog().Clear(); });
    m_console.AddCommand("stats", "Shows the frame rate and the times of the last second",
                         [this](ConsoleArguments) { ShowStatistics(); });
    m_console.AddCommand("hardware", "Shows the graphics card and the computer", [this](ConsoleArguments)
                         { ui::LogHardware(ui::DescribeHardware(m_renderContext, &m_platform.GetAudio())); });
    m_console.AddSwitch(
        "developer",
        "Shows debug messages, also in the log file, and with r_triggers a loudspeaker at triggers with sounds",
        {.defaultValue = m_consoleView.GetLog().AreDebugMessagesShown(),
         .get = [this] { return m_consoleView.GetLog().AreDebugMessagesShown(); },
         .set = [this](bool bShow) { ShowDebugMessages(bShow); }});
    m_console.AddCommand("saveconfig", "Keeps developer, r_vsync and all cl_ and s_ variables for the next start",
                         [this](ConsoleArguments) { SaveSettings(); });
}

void CEngine::AddViewVariables()
{
    m_console.AddChoice("r_style",
                        "How objects are drawn: all in one color, with their textures or in the color of each texture",
                        m_viewSettings.eStyle, {"flat", "textured", "colors"});
    m_console.AddChoice("r_terrain", "Shows the terrain, with the edges of its cells as a grid",
                        m_viewSettings.eTerrainView, {"off", "surface", "grid"});
    m_console.AddChoice("r_bounds", "Shows the box around every object, or the hull from the game data",
                        m_viewSettings.eBoxView, {"off", "box", "hull"});
    m_console.AddSwitch("r_wireframe", "Shows the edges of the objects and the grid of the terrain",
                        m_viewSettings.bWireframe);
    m_console.AddSwitch("r_relief", "Lights textures with a relief by it", m_viewSettings.bRelief);
    m_console.AddSwitch("r_fog", "Shows the fog of the level", m_viewSettings.bFog);
    m_console.AddSwitch("r_sky", "Shows the clouds of the level", m_viewSettings.bSky);
    m_console.AddSwitch("r_hidden", "Shows objects the game does not draw", m_viewSettings.bHidden);
    m_console.AddSwitch("r_triggers", "Shows the volumes of the triggers", m_viewSettings.bTriggers);
    m_console.AddSwitch("r_vsync", "Waits for the screen for each picture, against tearing",
                        {.defaultValue = CConfig().IsVSyncEnabled(),
                         .get = [this] { return m_renderContext.IsVSync(); },
                         .set = [this](bool bOn) { m_renderContext.SetVSync(bOn); }});

    m_console.AddSwitch("cl_showfps", "Shows the frame rate at the top right, also without the debug bar", m_bShowFps);
    m_console.AddSwitch("cl_showloc", "Shows where the camera is, below the frame rate", m_bShowLocation);
    m_console.AddNumber("cl_fov", "Vertical field of view in levels, in degrees", m_cameraSettings.flFieldOfView,
                        SCameraSettings::MIN_FIELD_OF_VIEW, SCameraSettings::MAX_FIELD_OF_VIEW);
    m_console.AddNumber("cl_speed", "Speed of the flying camera in meters per second", m_cameraSettings.flFlySpeed,
                        SCameraSettings::MIN_FLY_SPEED, SCameraSettings::MAX_FLY_SPEED);
    m_console.AddNumber("cl_sensitivity", "Speed of the mouse, times the usual one", m_cameraSettings.flMouseFactor,
                        SCameraSettings::MIN_MOUSE_FACTOR, SCameraSettings::MAX_MOUSE_FACTOR);
    m_console.AddSwitch("cl_invertmouse", "Moving the mouse up looks down", m_cameraSettings.bInvertMouseY);
}

void CEngine::AddSoundVariables()
{
    CAudioDevice& audio = m_platform.GetAudio();
    m_console.AddNumber("s_volume", "Volume of everything that plays",
                        {.defaultValue = m_soundSettings.flVolume,
                         .get = [this] { return m_soundSettings.flVolume; },
                         .set =
                             [this, &audio](float flVolume)
                         {
                             m_soundSettings.flVolume = flVolume;
                             audio.SetVolume(flVolume);
                         }},
                        0.0F, 1.0F);
    m_console.AddText("s_output", "The sound output by its name, see outputs; empty for the one of the system",
                      {.defaultValue = m_soundSettings.strOutput,
                       .get = [this] { return m_soundSettings.strOutput; },
                       .set =
                           [this, &audio](const std::string& strOutput)
                       {
                           m_soundSettings.strOutput = strOutput;
                           audio.SetOutput(strOutput);
                       }});
    m_console.AddSwitch("s_originalpanning",
                        "Shares sounds between left and right as the original game does, for stereo; without it, "
                        "sounds behind are quieter than in front",
                        {.defaultValue = m_soundSettings.bOriginalPanning,
                         .get = [this] { return m_soundSettings.bOriginalPanning; },
                         .set =
                             [this, &audio](bool bOriginal)
                         {
                             m_soundSettings.bOriginalPanning = bOriginal;
                             audio.SetOriginalPanning(bOriginal);
                         }});
    m_console.AddSwitch("s_originalcutoff",
                        "Ends ambient sounds that play once where their trigger ends, as the original game does; "
                        "without it, they play to their end",
                        {.defaultValue = m_soundSettings.bOriginalCutoff,
                         .get = [this] { return m_soundSettings.bOriginalCutoff; },
                         .set =
                             [this](bool bOriginal)
                         {
                             m_soundSettings.bOriginalCutoff = bOriginal;
                             m_triggerSounds.SetOriginalCutoff(bOriginal);
                         }});
    m_console.AddSwitch("s_reverb", "The reverb of the rooms, for sounds that come from a place",
                        {.defaultValue = m_soundSettings.bReverb,
                         .get = [this] { return m_soundSettings.bReverb; },
                         .set =
                             [this, &audio](bool bReverb)
                         {
                             m_soundSettings.bReverb = bReverb;
                             audio.SetReverbEnabled(bReverb);
                         }});
    m_console.AddSwitch("s_subtitles", "Shows what is spoken at the bottom of the picture",
                        {.defaultValue = m_soundSettings.bSubtitles,
                         .get = [this] { return m_soundSettings.bSubtitles; },
                         .set = [this](bool bSubtitles) { m_soundSettings.bSubtitles = bSubtitles; }});
}

void CEngine::AddLevelCommand(std::string strUsage, std::string strHelp,
                              std::function<void(CWorldViewer&, ConsoleArguments)> run, CConsole::Suggest suggest)
{
    m_console.AddCommand(
        std::move(strUsage), std::move(strHelp),
        [this, run = std::move(run)](ConsoleArguments arguments)
        {
            if (m_upWorld)
            {
                run(*m_upWorld, arguments);
            }
            else
            {
                LogWarning("No level is open, map <name> opens one");
            }
        },
        std::move(suggest));
}

void CEngine::AddLevelCommands()
{
    m_console.AddCommand(
        "map <name>", "Opens a level by its name in the game folder or by its path",
        [this](ConsoleArguments arguments)
        {
            const auto file = toolkit::FindLevelFile(arguments[0], toolkit::PathFromUtf8(m_config.GetGameDataPath()));
            if (!file)
            {
                LogWarning("There is no level '{}', maps lists them", arguments[0]);
                return;
            }
            m_strLevelToOpen = toolkit::PathToUtf8(*file);
            m_iPicturesBeforeOpening = PICTURES_BEFORE_OPENING;
            LogInfo("Loading '{}' ...", m_strLevelToOpen);
        },
        [this] { return toolkit::ListLevelNames(toolkit::PathFromUtf8(m_config.GetGameDataPath())); });
    m_console.AddCommand("maps", "Lists the levels in the game folder", [this](ConsoleArguments) { ListLevels(); });

    const CConsole::Suggest suggestPlacements = [this]
    { return m_upWorld ? m_upWorld->GetPlacementNames() : std::vector<std::string>(); };
    AddLevelCommand("noclip", "Switches between flying and walking",
                    [](CWorldViewer& world, ConsoleArguments) { world.ToggleWalking(); });
    AddLevelCommand("getpos", "Shows where the camera is, as a line for setpos",
                    [](CWorldViewer& world, ConsoleArguments) { ShowPosition(world.GetCamera()); });
    AddLevelCommand("setpos <x> <y> <z> [yaw] [pitch]", "Puts the camera there, with angles in degrees", SetPosition);
    AddLevelCommand(
        "select <name>", "Selects a placement by its name or a part of it",
        [](CWorldViewer& world, ConsoleArguments arguments) { SelectByName(world, arguments[0]); }, suggestPlacements);
    AddLevelCommand(
        "goto [name]", "Flies to a placement, or without a name to the selected one",
        [](CWorldViewer& world, ConsoleArguments arguments)
        {
            if (arguments.empty() && !world.GetSelectedPlacement())
            {
                LogWarning("Nothing is selected");
            }
            else if (arguments.empty() || SelectByName(world, arguments[0]))
            {
                world.FlyToSelection();
            }
        },
        suggestPlacements);
}

void CEngine::AddSoundCommands()
{
    m_console.AddSwitch("g_triggers",
                        "Lets the triggers of the level fire while the camera moves; switched on again, the level "
                        "starts over for them",
                        {.defaultValue = true,
                         .get = [this] { return m_levelTriggers.IsEnabled(); },
                         .set = [this](bool bOn) { m_levelTriggers.SetEnabled(bOn); }});
    m_console.AddCommand("outputs", "Lists the sound outputs for s_output",
                         [this](ConsoleArguments) { ListOutputs(); });
    m_console.AddCommand("stopsound", "Stops all sounds",
                         [this](ConsoleArguments)
                         {
                             m_triggerSounds.StopAll();
                             m_sounds.StopAll();
                         });
    AddLevelCommand("resettriggers", "Lets the triggers fire as if the level had just begun",
                    [this](CWorldViewer&, ConsoleArguments) { m_levelTriggers.Reset(); });
    AddLevelCommand("playtrigger", "Plays the sounds of the selected trigger as if it fired",
                    [this](CWorldViewer& world, ConsoleArguments) { m_triggerSounds.PlaySelected(world); });
    const CConsole::Suggest suggestSounds = [this]
    { return m_upWorld ? ListTriggerSounds(*m_upWorld) : std::vector<std::string>(); };
    AddLevelCommand(
        "play <sound>", "Plays a sound by its name, without a place",
        [this](CWorldViewer&, ConsoleArguments arguments) { m_sounds.Play(arguments[0]); }, suggestSounds);
    AddLevelCommand(
        "playat <sound>", "Plays a sound by its name at the selected placement",
        [this](CWorldViewer& world, ConsoleArguments arguments)
        {
            if (const std::optional<SVector3> position = GetSelectedPosition(world))
            {
                m_sounds.Play(arguments[0], {.position = position});
            }
            else
            {
                LogWarning("Nothing is selected, select <name> does it");
            }
        },
        suggestSounds);
}

void CEngine::ApplySettings()
{
    m_soundSettings = m_config.GetSound();
    m_platform.GetAudio().SetVolume(m_soundSettings.flVolume);
    m_platform.GetAudio().SetOutput(m_soundSettings.strOutput);
    m_platform.GetAudio().SetOriginalPanning(m_soundSettings.bOriginalPanning);
    m_triggerSounds.SetOriginalCutoff(m_soundSettings.bOriginalCutoff);
    m_platform.GetAudio().SetReverbEnabled(m_soundSettings.bReverb);
    const SViewerSettings& settings = m_config.GetViewer();
    m_cameraSettings = settings.camera;
    m_bShowFps = settings.bShowFps;
    m_bShowLocation = settings.bShowLocation;
    // Debug builds show them anyway.
    if (settings.bDebugMessages)
    {
        ShowDebugMessages(true);
    }
}

void CEngine::SaveSettings()
{
    SViewerSettings settings = m_config.GetViewer();
    settings.camera = m_cameraSettings;
    settings.bShowFps = m_bShowFps;
    settings.bShowLocation = m_bShowLocation;
    // A debug build starts with debug messages whatever the file says, so
    // that it leaves the setting as it is.
    if constexpr (!DEBUG_BUILD)
    {
        settings.bDebugMessages = m_consoleView.GetLog().AreDebugMessagesShown();
    }
    m_config.SetViewer(settings);
    m_config.SetSound(m_soundSettings);
    m_config.SetVSync(m_renderContext.IsVSync());
    m_config.Save();
}

void CEngine::ShowDebugMessages(bool bShow)
{
    m_consoleView.GetLog().ShowDebugMessages(bShow);
    SetDebugLogging(bShow);
}

void CEngine::ListLevels() const
{
    const std::string& strFolder = m_config.GetGameDataPath();
    if (strFolder.empty())
    {
        LogWarning("The game folder is not set, see game.data_path in cfg/amber.toml");
        return;
    }
    const std::vector<std::string> vecNames = toolkit::ListLevelNames(toolkit::PathFromUtf8(strFolder));
    for (const std::string& strName : vecNames)
    {
        LogInfo("  {}", strName);
    }
    LogInfo("{} levels in '{}'", vecNames.size(), strFolder);
}

void CEngine::ListOutputs() const
{
    const std::vector<std::string> vecNames = ListAudioOutputs();
    for (const std::string& strName : vecNames)
    {
        LogInfo("  {}", strName);
    }
    const CAudioDevice& audio = m_platform.GetAudio();
    LogInfo("{} sound outputs, in use: {}", vecNames.size(), audio.HasOutput() ? audio.DescribeOutput() : "none");
}

void CEngine::ShowStatistics() const
{
    LogInfo("{:.0f} frames/s, V-Sync {}", m_report.dFramesPerSecond, m_renderContext.IsVSync() ? "on" : "off");
    LogInfo("{:<12}{:>9}{:>9}{:>9}", "ms", "average", "99 %", "maximum");
    for (const STimeRow& row : GetTimeRows(m_report))
    {
        LogInfo("{:<12}{:>9.2f}{:>9.2f}{:>9.2f}", row.szName, row.times.dAverage, row.times.dHigh, row.times.dMax);
    }
    LogInfo("{}", DescribeDrawCounts(m_report.drawCounts));
}

} // namespace amber
