/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    engine.cpp
 * Purpose: Main loop: events, fixed simulation steps, drawing the viewers
 *          and the debug overlay.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/engine.hpp"

#include "audio/audio_device.hpp"
#include "core/log.hpp"
#include "core/log_archive.hpp"
#include "core/measure_run.hpp"
#include "platform/application.hpp"
#include "platform/paths.hpp"
#include "render/render_state.hpp"
#include "toolkit/files.hpp"
#include "toolkit/hint_text.hpp"
#include "ui/hardware_view.hpp"
#include "ui/overlay_text.hpp"
#include "ui/sound_triggers.hpp"
#include "ui/theme.hpp"
#include "viewer/model_viewer.hpp"
#include "viewer/world_viewer.hpp"

#include <imgui.h>

#include <SDL3/SDL.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace amber
{

namespace
{

constexpr double STATISTICS_INTERVAL_SECONDS = 1.0;
constexpr double MILLISECONDS_PER_SECOND = 1000.0;
// Pause per frame while minimized, because V-Sync may not block then.
constexpr Uint32 MINIMIZED_DELAY_MS = 10;
// A press with the overlay open that moves the mouse less than this many
// pixels is a click, which selects, not a drag.
constexpr float CLICK_DISTANCE = 4.0F;
// The sound of the buttons in the menus of the game, found by listening: the
// CRC32 of "dino - trex foot".
constexpr std::uint32_t MENU_CLICK = 0x15E936B2;

} // namespace

CEngine::CEngine(CApplication& application, std::string strVersion, SViewOptions viewOptions)
    : m_config(application.GetConfig()), m_strLayoutFile(application.GetConfigDirectory() + "amber_render.ini"),
      m_strVersion(std::move(strVersion)), m_viewOptions(std::move(viewOptions)),
      m_debugOverlay(m_renderContext, m_platform.GetAudio(), m_sounds, m_triggerSounds, m_levelTriggers, m_viewSettings,
                     m_report, m_strVersion),
      m_consoleView(m_console, *application.GetLogHistory())
{
    AddConsoleCommands();
    ApplySettings();
}

// The members go by their order, see engine.hpp.
CEngine::~CEngine() = default;

int CEngine::Run()
{
    if (!Initialize())
    {
        return 1;
    }

    m_bRunning = true;
    Uint64 uLastTime = SDL_GetTicksNS();
    while (m_bRunning)
    {
        const Uint64 uNow = SDL_GetTicksNS();
        const double dFrameSeconds = static_cast<double>(uNow - uLastTime) / static_cast<double>(SDL_NS_PER_SECOND);
        uLastTime = uNow;
        m_frameTimer.AddFrameTime(dFrameSeconds);

        ProcessEvents();
        m_console.RunPending();

        while (m_bRunning && m_frameTimer.ConsumeTick())
        {
            Update();
            m_input.ConsumePresses();
        }
        UpdateLevel(dFrameSeconds);
        const Uint64 uUpdated = SDL_GetTicksNS();

        if (m_platform.GetWindow().IsMinimized())
        {
            SDL_Delay(MINIMIZED_DELAY_MS);
        }
        else
        {
            Render(m_frameTimer.GetAlpha());
            const Uint64 uRendered = SDL_GetTicksNS();
            const SWorkTimes work{
                .dUpdateMilliseconds = static_cast<double>(uUpdated - uNow) / static_cast<double>(SDL_NS_PER_MS),
                .dRenderMilliseconds = static_cast<double>(uRendered - uUpdated) / static_cast<double>(SDL_NS_PER_MS)};
            m_updateTimes.Add(work.dUpdateMilliseconds);
            m_renderTimes.Add(work.dRenderMilliseconds);
            m_frameTimes.Add(dFrameSeconds * MILLISECONDS_PER_SECOND);
            m_renderContext.Present();
            ++m_iFrameCount;
            if (m_upMeasure && !StepMeasuring(dFrameSeconds, work))
            {
                m_bRunning = false;
            }
        }

        LogStatistics(dFrameSeconds);
        if (!m_strLevelToOpen.empty() && --m_iPicturesBeforeOpening <= 0)
        {
            OpenLevel(std::exchange(m_strLevelToOpen, {}), "");
        }
    }

    // Also when the run was stopped early, with the levels done so far.
    if (m_upMeasure)
    {
        WriteMeasureTable();
    }
    return 0;
}

bool CEngine::Initialize()
{
    // A measuring run plays nothing, and loading sounds would disturb its times.
    const SPlatformSettings platform{.strTitle = "Amber Render", .bGamepads = true, .bAudio = !m_viewOptions.bMeasure};
    if (!m_platform.Start(m_config, platform, CRenderContext::PrepareWindow()) ||
        !m_renderContext.Create(m_platform.GetWindow().GetSdlWindow(), m_config.IsVSyncEnabled()))
    {
        return false;
    }
    ui::LogHardware(ui::DescribeHardware(m_renderContext, &m_platform.GetAudio()));
    // Without Dear ImGui the engine runs on, only without the overlay.
    if (!m_imgui.Start(m_platform.GetWindow(), m_strLayoutFile.c_str(), false))
    {
        m_imgui.Stop();
        LogWarning("The debug overlay and the console are not available");
    }
    else
    {
        // So that the title of a window cannot get lost behind the bar.
        ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
        m_consoleView.SetFont(ui::LoadMonospaceFont().pFont);
        m_soundPicture = ui::LoadSoundPicture(GetBaseDirectory());
    }

    if (m_viewOptions.bMeasure)
    {
        if (m_viewOptions.vecMeasureLevels.empty())
        {
            LogError("Nothing to measure: name level files or a folder, or set game.data_path in the config");
            return false;
        }
        LogInfo("Measuring {} levels, each with and without V-Sync", m_viewOptions.vecMeasureLevels.size());
        m_upMeasure = std::make_unique<CMeasureRun>(m_viewOptions.vecMeasureLevels);
    }
    else if (!m_viewOptions.strFile.empty() && m_viewOptions.bWorld)
    {
        return OpenLevel(m_viewOptions.strFile, m_viewOptions.strObject);
    }
    else if (!m_viewOptions.strFile.empty())
    {
        m_upViewer = std::make_unique<CModelViewer>(m_viewSettings, m_cameraSettings);
        return m_upViewer->Load(m_viewOptions.strFile, m_viewOptions.strObject);
    }
    return true;
}

bool CEngine::OpenLevel(const std::string& strFile, const std::string& strObject)
{
    CloseHint();
    // The old one goes first, so that two never fill the memory at once.
    m_upViewer.reset();
    m_upWorld.reset();
    m_levelTriggers.Close();
    m_triggerSounds.StopAll();
    m_sounds.Close();
    m_debugOverlay.Reset();
    auto upWorld = std::make_unique<CWorldViewer>(m_viewSettings, m_cameraSettings);
    if (!upWorld->Load(strFile, strObject))
    {
        return false;
    }
    m_upWorld = std::move(upWorld);
    m_strLevelPath = strFile;
    if (!m_upMeasure)
    {
        m_sounds.Open(strFile);
        m_levelTriggers.Open(*m_upWorld, strFile);
    }
    return true;
}

void CEngine::UpdateLevel(double dFrameSeconds)
{
    CAudioDevice& audio = m_platform.GetAudio();
    audio.Update();
    if (m_upWorld)
    {
        const SFlyCamera& camera = m_upWorld->GetCamera();
        audio.SetListener(camera.position, camera.GetForward());
    }
    m_sounds.Update();
    if (m_upWorld && !m_strHint)
    {
        m_levelTriggers.Update(*m_upWorld, dFrameSeconds);
        m_triggerSounds.Update(m_upWorld->GetCamera().position, dFrameSeconds);
        m_triggerTexts.Update(dFrameSeconds);
        m_sounds.UpdateSubtitles(dFrameSeconds);
    }
}

void CEngine::ProcessEvents()
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        if (event.type == SDL_EVENT_QUIT)
        {
            m_bRunning = false;
        }
        if (CInput::IsConsoleKeyDown(event))
        {
            if (!event.key.repeat)
            {
                SetConsole(!m_consoleView.IsOpen());
            }
            continue;
        }
        if (m_consoleView.IsOpen() && event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE)
        {
            SetConsole(false);
            continue;
        }
        // Only while it is drawn: Dear ImGui keeps the events until its next
        // frame.
        if (IsUiOpen())
        {
            m_imgui.ProcessEvent(event);
        }
        if (IsForGame(event))
        {
            m_input.HandleEvent(event);
        }
    }
}

void CEngine::Update()
{
    ++m_iTickCount;

    for (int i = 0; i < static_cast<int>(EAction::COUNT); ++i)
    {
        const EAction eAction = static_cast<EAction>(i);
        if (m_input.WasPressed(eAction))
        {
            LogDebug("Input: {} pressed", GetActionName(eAction));
        }
    }

    if (m_input.WasPressed(EAction::TOGGLE_OVERLAY) && m_imgui.IsStarted())
    {
        SetOverlay(!m_bOverlay);
    }
    // A press of Menu closes the console or the menu of the bar, else clears the
    // selection, closes the overlay or frees the mouse; once none of these is
    // left, it quits. With the console open only a gamepad gets here.
    if (m_input.WasPressed(EAction::MENU))
    {
        if (m_consoleView.IsOpen())
        {
            SetConsole(false);
        }
        else if (m_strHint)
        {
            ConfirmHint();
        }
        else if ((m_bOverlay && m_debugOverlay.CloseMenu()) || (m_upWorld && m_upWorld->ClearSelection()))
        {
            // Done with this press.
        }
        else if (m_bOverlay)
        {
            SetOverlay(false);
        }
        else if (m_platform.GetWindow().IsMouseCaptured())
        {
            m_platform.GetWindow().SetMouseCaptured(false);
        }
        else
        {
            m_bRunning = false;
        }
    }
    else if (m_input.WasPressed(EAction::PRIMARY) && !m_platform.GetWindow().IsMouseCaptured() && !IsUiOpen())
    {
        m_platform.GetWindow().SetMouseCaptured(true);
    }

    // Always consumed, so that movement cannot pile up.
    float flMouseX = 0.0F;
    float flMouseY = 0.0F;
    m_input.ConsumeMouseDelta(flMouseX, flMouseY);

    if (m_input.WasPressed(EAction::HINT))
    {
        if (m_strHint)
        {
            ConfirmHint();
        }
        else
        {
            OpenHint();
        }
    }
    if (m_strHint)
    {
        return;
    }

    // With the overlay open the mouse stays free and turns the camera while a
    // button is held that was pressed in the scene. A press that hardly moves
    // selects what lies under the mouse when it is let go.
    if (m_bOverlay)
    {
        if (m_input.WasPressed(EAction::PRIMARY))
        {
            m_bDragging = true;
            m_flDragDistance = 0.0F;
        }
        if (m_bDragging)
        {
            m_flDragDistance += std::abs(flMouseX) + std::abs(flMouseY);
            if (!m_input.IsDown(EAction::PRIMARY))
            {
                m_bDragging = false;
                if (m_flDragDistance < CLICK_DISTANCE)
                {
                    SelectAtMouse();
                }
            }
        }
    }
    const bool bLook = m_platform.GetWindow().IsMouseCaptured() || (m_bDragging && m_flDragDistance >= CLICK_DISTANCE);

    if (m_upViewer)
    {
        m_upViewer->Update(m_input, bLook, flMouseX, flMouseY);
    }
    if (m_upWorld)
    {
        m_upWorld->Update(m_input, bLook, flMouseX, flMouseY);
    }
}

void CEngine::Render(double dAlpha)
{
    CollectGpuTimes();
    int iWidth = 0;
    int iHeight = 0;
    m_platform.GetWindow().GetPixelSize(iWidth, iHeight);
    m_worldGpuTimer.Begin();
    m_report.drawCounts = {};
    if (!m_upViewer && !m_upWorld)
    {
        ClearPicture(iWidth, iHeight, {0.95F, 0.62F, 0.15F}); // amber
    }
    else
    {
        // While a hint stops the level, there is no way on to the next step.
        m_report.drawCounts = RenderViewers(iWidth, iHeight, m_strHint ? 1.0 : dAlpha);
    }
    m_worldGpuTimer.End();
    UpdateTitle();
    const bool bLocation = m_bShowLocation && m_upWorld;
    const bool bCornerAlone = (m_bShowFps || bLocation) && !m_bOverlay && !m_upMeasure && m_imgui.IsStarted();
    const bool bSounds = AreSoundsShown();
    if (!bSounds)
    {
        m_debugOverlay.ForgetPointedSound();
    }
    const std::string& strText = m_triggerTexts.GetText();
    const std::string& strSubtitle = m_sounds.GetSubtitle();
    const bool bSubtitle = !strSubtitle.empty() && m_soundSettings.bSubtitles;
    const bool bText = (!strText.empty() || bSubtitle) && !m_upMeasure && m_imgui.IsStarted();
    bool bCloseHint = false;
    if (m_bOverlay || bCornerAlone || bSounds || bText || m_strHint || m_consoleView.IsVisible())
    {
        m_imgui.BeginFrame();
        if (bText)
        {
            // Below the bar while that is open.
            const ImGuiViewport& viewport = *ImGui::GetMainViewport();
            ImDrawList& drawList = *ImGui::GetBackgroundDrawList();
            ui::DrawOverlayText(drawList, viewport.WorkPos, viewport.WorkSize, strText);
            if (bSubtitle)
            {
                ui::DrawSubtitle(drawList, viewport.WorkPos, viewport.WorkSize, strSubtitle);
            }
        }
        if (m_strHint)
        {
            const ImGuiViewport& viewport = *ImGui::GetMainViewport();
            bCloseHint = ui::DrawHint(viewport.Pos, viewport.Size, *m_strHint);
        }
        if (bSounds)
        {
            m_debugOverlay.DrawSounds(*m_upWorld, m_soundPicture, m_bOverlay);
        }
        if (m_bOverlay)
        {
            m_debugOverlay.Draw(m_upWorld.get(), m_upViewer.get(), bLocation);
        }
        else if (bCornerAlone)
        {
            m_debugOverlay.DrawCorner(m_bShowFps,
                                      bLocation ? std::optional(m_upWorld->GetCamera().position) : std::nullopt);
        }
        if (m_consoleView.IsVisible())
        {
            m_consoleView.Draw();
        }
        m_overlayGpuTimer.Begin();
        m_imgui.EndFrame();
        m_overlayGpuTimer.End();
    }
    if (bCloseHint)
    {
        ConfirmHint();
    }
}

void CEngine::UpdateTitle()
{
    std::string strTitle = "Amber Render";
    if (m_upMeasure)
    {
        strTitle += " - measuring " + m_upMeasure->Describe();
    }
    else if (m_upWorld)
    {
        strTitle = m_upWorld->GetTitle();
    }
    else if (m_upViewer)
    {
        strTitle = m_upViewer->GetTitle();
    }
    if (strTitle != m_strTitle)
    {
        m_platform.GetWindow().SetTitle(strTitle);
        m_strTitle = std::move(strTitle);
    }
}

void CEngine::CollectGpuTimes()
{
    double dMilliseconds = 0.0;
    while (m_worldGpuTimer.TakeResult(dMilliseconds))
    {
        m_worldGpuTimes.Add(dMilliseconds);
        if (m_upMeasure)
        {
            m_upMeasure->AddGpuTime(dMilliseconds);
        }
    }
    while (m_overlayGpuTimer.TakeResult(dMilliseconds))
    {
        m_overlayGpuTimes.Add(dMilliseconds);
    }
}

SDrawCounts CEngine::RenderViewers(int iWidth, int iHeight, double dAlpha)
{
    // Without a picture, for example at the size 0, the viewers draw straight
    // into the window.
    const bool bOffscreen = m_framebuffer.Resize(iWidth, iHeight);
    if (bOffscreen)
    {
        m_framebuffer.Bind();
    }
    const SDrawCounts counts =
        m_upViewer ? m_upViewer->Render(iWidth, iHeight, dAlpha) : m_upWorld->Render(iWidth, iHeight, dAlpha);
    if (bOffscreen)
    {
        m_framebuffer.CopyToWindow(iWidth, iHeight);
    }
    return counts;
}

bool CEngine::StepMeasuring(double dFrameSeconds, const SWorkTimes& work)
{
    const std::size_t uRows = m_upMeasure->GetRows().size();
    m_upMeasure->AddFrame(dFrameSeconds, work, m_report.drawCounts.uDrawCalls, m_report.drawCounts.uTriangles);
    if (m_upMeasure->GetRows().size() > uRows)
    {
        const SMeasureRow& row = m_upMeasure->GetRows().back();
        LogInfo("Measured {} with V-Sync {}: {:.0f} frames/s; ms average, 99 %, maximum: frame {}, update {}, "
                "render {}, GPU {}; {} draw calls, {} triangles",
                row.strLevel, row.bVSync ? "on" : "off", row.dFramesPerSecond, FormatTimes(row.frame),
                FormatTimes(row.update), FormatTimes(row.render), FormatTimes(row.gpu), row.uDrawCalls, row.uTriangles);
    }

    while (const std::optional<std::string> level = m_upMeasure->TakeLevelToLoad())
    {
        if (OpenLevel(*level, ""))
        {
            // As the game shows it.
            m_viewSettings.eTerrainView = m_upWorld->HasSurface() ? ETerrainView::SURFACE : ETerrainView::OFF;
            // From above, so that the times stay comparable with earlier runs.
            const SFlyCamera overview = m_upWorld->GetWorld().GetStartCamera({});
            m_upWorld->PlaceCamera(overview.position, overview.flYaw, overview.flPitch);
            m_flMeasureStartYaw = m_upWorld->GetCameraYaw();
            break;
        }
        LogWarning("Measuring skips '{}'", *level);
        m_upMeasure->SkipLevel();
    }
    if (m_upMeasure->IsDone())
    {
        return false;
    }

    if (m_renderContext.IsVSync() != m_upMeasure->WantsVSync())
    {
        m_renderContext.SetVSync(m_upMeasure->WantsVSync());
    }
    if (m_upWorld)
    {
        m_upWorld->SetCameraYaw(m_flMeasureStartYaw + m_upMeasure->GetTurnAngle());
    }
    return true;
}

void CEngine::WriteMeasureTable() const
{
    const std::vector<SMeasureRow>& vecRows = m_upMeasure->GetRows();
    if (vecRows.empty())
    {
        LogWarning("The measuring run ended before any level was measured");
        return;
    }
    const std::tm now = ToLocalTime(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
    int iWidth = 0;
    int iHeight = 0;
    m_platform.GetWindow().GetPixelSize(iWidth, iHeight);

    std::string strText = "# Frame times of Amber Render\n\n";
    strText += std::format("Version {}, measured {}{}.\n\n", m_strVersion, FormatDateTime(now),
                           m_upMeasure->IsDone() ? "" : ", stopped early");
    strText += std::format("Window {} x {} pixels. Each level waits {:.0f} s after loading and after switching "
                           "V-Sync, then the camera turns once around in {:.0f} s above the middle of the level, with "
                           "the surface of the terrain shown where the level has one. "
                           "Times in milliseconds as average / 99 % / maximum over that turn; draw calls and "
                           "triangles are the most of one frame.\n\n",
                           iWidth, iHeight, CMeasureRun::SETTLE_SECONDS, CMeasureRun::TURN_SECONDS);
    for (const ui::SHardwareLine& line : ui::DescribeHardware(m_renderContext))
    {
        strText += std::format("- {}: {}\n", line.strName, line.strValue);
    }
    strText += "\n" + FormatMeasureTable(vecRows);

    const std::string strFolder = GetBaseDirectory() + "logs";
    const std::string strPath =
        std::format("{}/measure_{:04}-{:02}-{:02}_{:02}-{:02}-{:02}.md", strFolder, now.tm_year + 1900, now.tm_mon + 1,
                    now.tm_mday, now.tm_hour, now.tm_min, now.tm_sec);
    std::string strError;
    if (!toolkit::CreateFolders(toolkit::PathFromUtf8(strFolder), strError) ||
        !toolkit::WriteTextFile(toolkit::PathFromUtf8(strPath), strText, strError))
    {
        LogError("Cannot write the measurements to '{}': {}", strPath, strError);
        return;
    }
    LogInfo("Measurements written to '{}'", strPath);
}

bool CEngine::IsForGame(const SDL_Event& event) const
{
    if (!IsUiOpen())
    {
        return true;
    }
    const ImGuiIO& io = ImGui::GetIO();
    switch (event.type)
    {
        // Releases always pass, so that nothing stays held.
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            return m_bOverlay && !io.WantCaptureMouse;
        case SDL_EVENT_KEY_DOWN:
            return !m_consoleView.IsOpen() && !io.WantCaptureKeyboard;
        default:
            return true;
    }
}

void CEngine::SetConsole(bool bOpen)
{
    if (!m_imgui.IsStarted() || m_upMeasure)
    {
        return;
    }
    CWindow& window = m_platform.GetWindow();
    if (!bOpen)
    {
        m_consoleView.Close();
        if (m_bCaptureAfterConsole)
        {
            window.SetMouseCaptured(true);
        }
        return;
    }
    if (!IsUiOpen())
    {
        m_imgui.ForgetInput();
    }
    m_bCaptureAfterConsole = window.IsMouseCaptured();
    window.SetMouseCaptured(false);
    m_input.ReleaseAll();
    m_bDragging = false;
    m_consoleView.Open();
}

void CEngine::OpenHint()
{
    if (!m_upWorld || !m_imgui.IsStarted() || m_upMeasure)
    {
        return;
    }
    const std::optional<std::int32_t> hint = m_levelTriggers.GetHint();
    if (!hint)
    {
        LogInfo("The level has set no hint yet");
        return;
    }
    const auto vecPrograms = toolkit::FindGamePrograms(toolkit::PathFromUtf8(m_strLevelPath),
                                                       toolkit::PathFromUtf8(m_config.GetGameDataPath()),
                                                       toolkit::PathFromUtf8(m_config.GetGameProgramPath()));
    std::optional<std::string> text = toolkit::ReadHintText(vecPrograms, *hint);
    if (!text)
    {
        LogWarning("The text of hint {} was not found in a program of the game, see game.program_path in "
                   "cfg/amber.toml",
                   *hint);
        text = std::format("Hint {}: its text is in the program of the game (trespass.exe), which was not found. "
                           "Set program_path in cfg/amber.toml.",
                           *hint);
    }
    if (!IsUiOpen())
    {
        m_imgui.ForgetInput();
    }
    m_strHint = std::move(text);
    CWindow& window = m_platform.GetWindow();
    m_bCaptureAfterHint = window.IsMouseCaptured();
    window.SetMouseCaptured(false);
    m_bDragging = false;
    m_platform.GetAudio().SetPaused(true);
}

void CEngine::ConfirmHint()
{
    CloseHint();
    if (m_sounds.HasOutput() && !m_sounds.IsLoading())
    {
        m_sounds.PlayById(MENU_CLICK, {.strArchive = "Menu", .bByLevel = true});
    }
}

void CEngine::CloseHint()
{
    if (!m_strHint)
    {
        return;
    }
    m_strHint.reset();
    m_platform.GetAudio().SetPaused(false);
    // What was held or pressed meanwhile was not meant for the level.
    m_input.ReleaseAll();
    if (m_consoleView.IsOpen())
    {
        m_bCaptureAfterConsole = m_bCaptureAfterHint;
    }
    else if (m_bCaptureAfterHint && !m_bOverlay)
    {
        m_platform.GetWindow().SetMouseCaptured(true);
    }
}

void CEngine::SetOverlay(bool bOpen)
{
    if (bOpen && !IsUiOpen())
    {
        m_imgui.ForgetInput();
    }
    m_bOverlay = bOpen;
    m_debugOverlay.CloseMenu();
    m_bDragging = false;
    if (bOpen)
    {
        m_platform.GetWindow().SetMouseCaptured(false);
    }
    LogInfo("Debug overlay {}", bOpen ? "open" : "closed");
}

bool CEngine::AreSoundsShown()
{
    return m_upWorld && m_viewSettings.bTriggers && m_consoleView.GetLog().AreDebugMessagesShown() && !m_upMeasure &&
           m_imgui.IsStarted();
}

void CEngine::SelectAtMouse()
{
    if (!m_upWorld)
    {
        return;
    }
    if (const std::optional<std::size_t> sound = m_debugOverlay.GetPointedSound())
    {
        m_upWorld->SelectPlacement(*sound);
        m_debugOverlay.ShowSelection();
        return;
    }
    float flMouseX = 0.0F;
    float flMouseY = 0.0F;
    SDL_GetMouseState(&flMouseX, &flMouseY);
    int iWidth = 0;
    int iHeight = 0;
    SDL_GetWindowSize(m_platform.GetWindow().GetSdlWindow(), &iWidth, &iHeight);
    if (iWidth <= 0 || iHeight <= 0)
    {
        return;
    }
    const auto flWidth = static_cast<float>(iWidth);
    const auto flHeight = static_cast<float>(iHeight);
    m_upWorld->SelectAt((flMouseX / flWidth * 2.0F) - 1.0F, 1.0F - (flMouseY / flHeight * 2.0F), flWidth / flHeight);
    if (m_upWorld->GetSelectedPlacement())
    {
        m_debugOverlay.ShowSelection();
    }
}

void CEngine::LogStatistics(double dFrameSeconds)
{
    m_dStatisticsSeconds += dFrameSeconds;
    if (m_dStatisticsSeconds < STATISTICS_INTERVAL_SECONDS)
    {
        return;
    }

    m_report.dFramesPerSecond = m_iFrameCount / m_dStatisticsSeconds;
    m_report.frame = m_frameTimes.Summarize();
    m_report.update = m_updateTimes.Summarize();
    m_report.render = m_renderTimes.Summarize();
    m_report.worldGpu = m_worldGpuTimes.Summarize();
    m_report.overlayGpu = m_overlayGpuTimes.Summarize();

    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    m_input.GetMoveAxis(flMoveX, flMoveY);
    LogDebug("{:.0f} frames/s, V-Sync {}; ms average, 99 %, maximum: frame {}, update {}, render {}, GPU world {}; "
             "{} draw calls, {} triangles; {:.0f} ticks/s, move {:.2f} {:.2f}",
             m_report.dFramesPerSecond, m_renderContext.IsVSync() ? "on" : "off", FormatTimes(m_report.frame),
             FormatTimes(m_report.update), FormatTimes(m_report.render), FormatTimes(m_report.worldGpu),
             m_report.drawCounts.uDrawCalls, m_report.drawCounts.uTriangles, m_iTickCount / m_dStatisticsSeconds,
             flMoveX, flMoveY);

    m_dStatisticsSeconds = 0.0;
    m_iFrameCount = 0;
    m_iTickCount = 0;
    m_frameTimes.Clear();
    m_updateTimes.Clear();
    m_renderTimes.Clear();
    m_worldGpuTimes.Clear();
    m_overlayGpuTimes.Clear();
}

} // namespace amber
