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

#include "core/config.hpp"
#include "core/log.hpp"
#include "core/log_archive.hpp"
#include "core/measure_run.hpp"
#include "formats/text.hpp"
#include "platform/paths.hpp"
#include "render/render_state.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level_triggers.hpp"
#include "ui/bounds_choice.hpp"
#include "ui/hardware_view.hpp"
#include "ui/theme.hpp"
#include "ui/view_marker.hpp"
#include "viewer/model_viewer.hpp"
#include "viewer/world_viewer.hpp"

#include <imgui.h>

#include <SDL3/SDL.h>

#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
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
// Width of the Selected window in lines of text.
constexpr float SELECTION_WIDTH = 28.0F;
// Where the Placements window starts, in parts of the height of the window,
// and how wide it is in lines of text.
constexpr float PLACEMENTS_TOP = 0.3F;
constexpr float PLACEMENTS_HEIGHT = 0.6F;
constexpr float PLACEMENTS_WIDTH = 24.0F;

} // namespace

CEngine::CEngine(const CConfig& config, CLogHistory& logHistory, std::string strVersion, SViewOptions viewOptions)
    : m_config(config), m_strVersion(std::move(strVersion)), m_viewOptions(std::move(viewOptions)),
      m_consoleView(m_console, logHistory)
{
    AddConsoleCommands();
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
    const SPlatformSettings platform{.strTitle = "Amber Render", .bGamepads = true, .bAudio = false};
    if (!m_platform.Start(m_config, platform, CRenderContext::PrepareWindow()) ||
        !m_renderContext.Create(m_platform.GetWindow().GetSdlWindow(), m_config.IsVSyncEnabled()))
    {
        return false;
    }
    ui::LogHardware(ui::DescribeHardware(m_renderContext));
    // Without Dear ImGui the engine runs on, only without the overlay.
    if (!m_imgui.Start(m_platform.GetWindow(), nullptr, false))
    {
        m_imgui.Stop();
        LogWarning("The debug overlay and the console are not available");
    }
    else
    {
        m_consoleView.SetFont(ui::LoadMonospaceFont().pFont);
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
        m_upWorld = std::make_unique<CWorldViewer>();
        if (!m_upWorld->Load(m_viewOptions.strFile, m_viewOptions.strObject))
        {
            return false;
        }
        m_platform.GetWindow().SetTitle(m_upWorld->GetTitle());
    }
    else if (!m_viewOptions.strFile.empty())
    {
        m_upViewer = std::make_unique<CModelViewer>();
        if (!m_upViewer->Load(m_viewOptions.strFile, m_viewOptions.strObject))
        {
            return false;
        }
        m_platform.GetWindow().SetTitle(m_upViewer->GetTitle());
    }
    return true;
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
    // A press of Menu closes the console, else clears the selection, closes the
    // overlay or frees the mouse; once none of these is left, it quits. With the
    // console open only a gamepad gets here.
    if (m_input.WasPressed(EAction::MENU))
    {
        if (m_consoleView.IsOpen())
        {
            SetConsole(false);
        }
        else if (m_upWorld && m_upWorld->ClearSelection())
        {
            m_platform.GetWindow().SetTitle(m_upWorld->GetTitle());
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

    if (m_upViewer && m_upViewer->Update(m_input, bLook, flMouseX, flMouseY))
    {
        m_platform.GetWindow().SetTitle(m_upViewer->GetTitle());
    }
    if (m_upWorld && m_upWorld->Update(m_input, bLook, flMouseX, flMouseY))
    {
        m_platform.GetWindow().SetTitle(m_upWorld->GetTitle());
    }
}

void CEngine::Render(double dAlpha)
{
    CollectGpuTimes();
    int iWidth = 0;
    int iHeight = 0;
    m_platform.GetWindow().GetPixelSize(iWidth, iHeight);
    m_worldGpuTimer.Begin();
    m_drawCounts = {};
    if (!m_upViewer && !m_upWorld)
    {
        ClearPicture(iWidth, iHeight, {0.95F, 0.62F, 0.15F}); // amber
    }
    else
    {
        m_drawCounts = RenderViewers(iWidth, iHeight, dAlpha);
    }
    m_worldGpuTimer.End();
    if (m_bOverlay || m_consoleView.IsVisible())
    {
        m_imgui.BeginFrame();
        if (m_bOverlay)
        {
            DrawOverlay();
        }
        if (m_consoleView.IsVisible())
        {
            m_consoleView.Draw();
        }
        m_overlayGpuTimer.Begin();
        m_imgui.EndFrame();
        m_overlayGpuTimer.End();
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
    m_upMeasure->AddFrame(dFrameSeconds, work, m_drawCounts.uDrawCalls, m_drawCounts.uTriangles);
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
        // The old level goes first, so that two never fill the memory at once.
        m_upWorld.reset();
        auto upWorld = std::make_unique<CWorldViewer>();
        if (upWorld->Load(*level, ""))
        {
            m_upWorld = std::move(upWorld);
            m_upWorld->ShowTerrainSurface();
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
    std::string strTitle = "Amber Render - measuring " + m_upMeasure->Describe();
    if (strTitle != m_strMeasureTitle)
    {
        m_platform.GetWindow().SetTitle(strTitle);
        m_strMeasureTitle = std::move(strTitle);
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
                           "V-Sync, then the camera turns once around in {:.0f} s from where the level starts it, with "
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

void CEngine::AddConsoleCommands()
{
    m_console.AddCommand("quit", "Ends the program", [this](ConsoleArguments) { m_bRunning = false; });
    m_console.AddCommand("version", "Shows the version of the program",
                         [this](ConsoleArguments) { LogInfo("Amber Render {}", m_strVersion); });
    m_console.AddCommand("clear", "Empties the console, but not the log file",
                         [this](ConsoleArguments) { m_consoleView.GetLog().Clear(); });
    m_console.AddSwitch("developer", "Shows debug messages in the console and writes them into the log file",
                        {.defaultValue = m_consoleView.GetLog().AreDebugMessagesShown(),
                         .get = [this] { return m_consoleView.GetLog().AreDebugMessagesShown(); },
                         .set =
                             [this](bool bShow)
                         {
                             m_consoleView.GetLog().ShowDebugMessages(bShow);
                             SetDebugLogging(bShow);
                         }});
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

void CEngine::SetOverlay(bool bOpen)
{
    if (bOpen && !IsUiOpen())
    {
        m_imgui.ForgetInput();
    }
    m_bOverlay = bOpen;
    m_bDragging = false;
    if (bOpen)
    {
        m_platform.GetWindow().SetMouseCaptured(false);
    }
    LogInfo("Debug overlay {}", bOpen ? "open" : "closed");
}

void CEngine::SelectAtMouse() const
{
    if (!m_upWorld)
    {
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
}

void CEngine::DrawSelection()
{
    if (!m_upWorld || !m_upWorld->GetSelectedPlacement())
    {
        m_shownSelection.reset();
        return;
    }
    if (m_shownSelection != m_upWorld->GetSelectedPlacement())
    {
        m_shownSelection = m_upWorld->GetSelectedPlacement();
        m_detailsView.Reset();
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float flMargin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - flMargin, flMargin), ImGuiCond_FirstUseEver, ImVec2(1.0F, 0.0F));
    ImGui::SetNextWindowSize(ImVec2(flMargin * SELECTION_WIDTH, io.DisplaySize.y * 0.6F), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Selected"))
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::AMBER);
        ImGui::TextWrapped("%s", m_upWorld->GetSelectedLine().c_str());
        ImGui::PopStyleColor();
        if (ImGui::SmallButton("Fly There"))
        {
            m_upWorld->FlyToSelection();
        }
        if (const toolkit::SEntryDetails* pDetails = m_upWorld->GetSelectedDetails(); pDetails != nullptr)
        {
            // Of the links the engine follows only those to placements: it
            // selects the placement and flies there.
            const ui::SDetailsLink link = m_detailsView.Draw(*pDetails, std::nullopt, ui::ELinks::PLACEMENTS);
            if (link.placement)
            {
                m_upWorld->SelectPlacement(*link.placement);
                m_upWorld->FlyToSelection();
            }
        }
    }
    ImGui::End();
}

void CEngine::DrawPlacements()
{
    const std::vector<SPlacementRow>& vecRows = m_upWorld->GetPlacementRows();
    if (vecRows.empty())
    {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float flMargin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(flMargin, io.DisplaySize.y * PLACEMENTS_TOP), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(flMargin * PLACEMENTS_WIDTH, io.DisplaySize.y * PLACEMENTS_HEIGHT),
                             ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Placements"))
    {
        ImGui::End();
        return;
    }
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
        const std::optional<std::size_t> selected = m_upWorld->GetSelectedPlacement();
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
                    m_upWorld->SelectPlacement(uPlacement);
                    m_upWorld->FlyToSelection();
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", row.strClass.c_str());
            }
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

void CEngine::DrawSelectionMarker() const
{
    const ImGuiIO& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0.0F || io.DisplaySize.y <= 0.0F)
    {
        return;
    }
    const float flAspect = io.DisplaySize.x / io.DisplaySize.y;
    for (const SViewLine& line : m_upWorld->GetTriggerLines(flAspect))
    {
        ui::DrawViewLink(*ImGui::GetBackgroundDrawList(), ImVec2(0.0F, 0.0F), io.DisplaySize, {line.flX0, line.flY0},
                         {line.flX1, line.flY1}, ui::palette::TRIGGER);
    }
    const std::optional<SViewCircle> circle = m_upWorld->GetSelectionCircle(flAspect);
    if (!circle)
    {
        return;
    }
    const std::string strDistance = std::format("{:.0f} m", circle->flDistance);
    ui::DrawViewMarker(
        *ImGui::GetBackgroundDrawList(), ImVec2(0.0F, 0.0F), io.DisplaySize,
        {circle->flX, circle->flY, circle->flRadius, circle->flDistance, circle->bInFront, strDistance.c_str()});
}

void CEngine::DrawOverlay()
{
    const float flMargin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(flMargin, flMargin), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Amber Render", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextColored(ui::palette::TEXT_MUTED, "Version %s", m_strVersion.c_str());
        DrawFrameTimes();
        if (m_upWorld)
        {
            ImGui::TextUnformatted(m_upWorld->GetTitle().c_str());
        }
        else if (m_upViewer)
        {
            ImGui::TextUnformatted(m_upViewer->GetTitle().c_str());
        }
        ImGui::Separator();
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Escape clears the selection, F1 or Escape closes the overlay");
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Drag in the scene to turn, W A S D to move");
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "F2 opens the console");
        if (m_upWorld)
        {
            ImGui::TextColored(ui::palette::TEXT_DISABLED, "Click or I selects, Placements searches");
            ImGui::TextColored(ui::palette::TEXT_DISABLED, "H shows hidden objects, K triggers, X bounds");
            ImGui::Separator();
            DrawBoxChoice();
        }
        if (ImGui::CollapsingHeader("Hardware"))
        {
            ui::DrawHardware(ui::DescribeHardware(m_renderContext));
        }
    }
    ImGui::End();
    if (m_upWorld)
    {
        DrawSelectionMarker();
        DrawPlacements();
    }
    DrawSelection();
}

void CEngine::DrawBoxChoice()
{
    EBoxView eView = m_upWorld->GetBoxView();
    if (ui::DrawBoundsChoice(eView))
    {
        m_upWorld->SetBoxView(eView);
        m_platform.GetWindow().SetTitle(m_upWorld->GetTitle());
    }
}

void CEngine::LogStatistics(double dFrameSeconds)
{
    m_dStatisticsSeconds += dFrameSeconds;
    if (m_dStatisticsSeconds < STATISTICS_INTERVAL_SECONDS)
    {
        return;
    }

    m_dShownFramesPerSecond = m_iFrameCount / m_dStatisticsSeconds;
    m_shownFrameTimes = m_frameTimes.Summarize();
    m_shownUpdateTimes = m_updateTimes.Summarize();
    m_shownRenderTimes = m_renderTimes.Summarize();
    m_shownWorldGpuTimes = m_worldGpuTimes.Summarize();
    m_shownOverlayGpuTimes = m_overlayGpuTimes.Summarize();

    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    m_input.GetMoveAxis(flMoveX, flMoveY);
    LogDebug("{:.0f} frames/s, V-Sync {}; ms average, 99 %, maximum: frame {}, update {}, render {}, GPU world {}; "
             "{} draw calls, {} triangles; {:.0f} ticks/s, move {:.2f} {:.2f}",
             m_dShownFramesPerSecond, m_renderContext.IsVSync() ? "on" : "off", FormatTimes(m_shownFrameTimes),
             FormatTimes(m_shownUpdateTimes), FormatTimes(m_shownRenderTimes), FormatTimes(m_shownWorldGpuTimes),
             m_drawCounts.uDrawCalls, m_drawCounts.uTriangles, m_iTickCount / m_dStatisticsSeconds, flMoveX, flMoveY);

    m_dStatisticsSeconds = 0.0;
    m_iFrameCount = 0;
    m_iTickCount = 0;
    m_frameTimes.Clear();
    m_updateTimes.Clear();
    m_renderTimes.Clear();
    m_worldGpuTimes.Clear();
    m_overlayGpuTimes.Clear();
}

void CEngine::DrawFrameTimes()
{
    ImGui::TextColored(ui::palette::AMBER, "%.0f frames/s", m_dShownFramesPerSecond);
    ImGui::SameLine();
    bool bVSync = m_renderContext.IsVSync();
    if (ImGui::Checkbox("V-Sync", &bVSync))
    {
        m_renderContext.SetVSync(bVSync);
        LogInfo("V-Sync {}", m_renderContext.IsVSync() ? "on" : "off");
    }
    ImGui::SetItemTooltip("Waits for the screen; off, the frames show what the computer can do");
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
    const auto drawRow = [](const char* pszName, const char* pszTooltip, const SFrameTimes& times)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(pszName);
        ImGui::SetItemTooltip("%s", pszTooltip);
        for (const double dValue : {times.dAverage, times.dHigh, times.dMax})
        {
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", dValue);
        }
    };
    drawRow("Frame", "From the start of one frame to the next, waiting for V-Sync included", m_shownFrameTimes);
    drawRow("Update", "Events and steps of the game: our own work, without OpenGL", m_shownUpdateTimes);
    drawRow("Render", "Drawing up to Present; may hold waiting for the driver when its queue is full",
            m_shownRenderTimes);
    drawRow("GPU world", "The graphics card drawing the level or model and copying it into the window",
            m_shownWorldGpuTimes);
    drawRow("GPU overlay", "The graphics card drawing this overlay", m_shownOverlayGpuTimes);
    ImGui::EndTable();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "%zu draw calls, %zu meshes in %zu copies, %zu triangles",
                       m_drawCounts.uDrawCalls, m_drawCounts.uMeshes, m_drawCounts.uCopies, m_drawCounts.uTriangles);
}

} // namespace amber
