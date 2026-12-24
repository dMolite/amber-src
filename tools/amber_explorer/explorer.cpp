/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    explorer.cpp
 * Purpose: Window, Dear ImGui and frame loop of the explorer, see explorer.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "explorer.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "formats/audio.hpp"
#include "formats/text.hpp"
#include "help_windows.hpp"
#include "menu.hpp"
#include "render/imgui_renderer.hpp"
#include "render/render_state.hpp"
#include "status_bar.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/level_tree.hpp"
#include "toolkit/scene_blocks.hpp"
#include "ui/hardware_view.hpp"
#include "ui/theme.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <format>
#include <memory>
#include <utility>

namespace amber::explorer
{

namespace
{

// While minimized the loop only waits for events, at most this long.
constexpr Sint32 MINIMIZED_WAIT_MS = 100;

// The file dialog may read the filters until it reports the choice.
constexpr std::array<SDL_DialogFileFilter, 2> FILE_FILTERS = {{
    {"Levels, scenes and sounds (*.grf, *.scn, *.tpa)", "grf;scn;tpa"},
    {"All files", "*"},
}};
constexpr std::array<SDL_DialogFileFilter, 2> LEVEL_FILTERS = {{
    {"Levels (*.grf)", "grf"},
    {"All files", "*"},
}};
constexpr std::array<SDL_DialogFileFilter, 2> TEXTURE_FILTERS = {{
    {"Texture directories (*.pid)", "pid"},
    {"All files", "*"},
}};

// The picture of the Start panel, beside the program (copied there by CMake),
// and its size on the screen at 100 %.
constexpr const char* START_PICTURE = "resources/explorer/amber-explorer.png";
constexpr float START_PICTURE_SIZE = 160.0F;
// The loudspeaker at the triggers that play sounds, beside the program too.
constexpr const char* SOUND_PICTURE = "resources/explorer/sound.png";

// The steps on the Start panel: a word and what it means.
constexpr std::array<std::array<const char*, 2>, 3> START_STEPS = {{
    {"Uncover", "open a .grf or .scn level"},
    {"Catalogue", "search and sort its specimens"},
    {"Examine", "read bytes and fields under the lens"},
}};

// Moves the cursor so that an item of this width is centered in the window.
void CenterNext(float flWidth)
{
    const float flFree = ImGui::GetContentRegionAvail().x - flWidth;
    if (flFree > 0.0F)
    {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (flFree * 0.5F));
    }
}

void CenteredText(const ImVec4& color, const char* szText)
{
    CenterNext(ImGui::CalcTextSize(szText).x);
    ImGui::TextColored(color, "%s", szText);
}

// The section of the layout file that holds the recent files.
constexpr const char* SETTINGS_TYPE = "AmberRecentFiles";
constexpr const char* SETTINGS_FILE_KEY = "File=";

// A scene names its blocks through the level beside it and has no placements.
bool IsSceneFile(const std::filesystem::path& path)
{
    return formats::EqualsIgnoringCase(toolkit::PathToUtf8(path.extension()), ".scn");
}

void LogArchive(const toolkit::SAudioFile& archive)
{
    LogInfo("Opened '{}': {} sounds, {} sound material records", toolkit::PathToUtf8(archive.path),
            archive.archive.vecEntries.size(), archive.vecMaterials.size());
    const auto iDamaged = std::ranges::count_if(archive.vecSounds, [](const auto& sound) { return !sound; });
    if (iDamaged != 0)
    {
        LogWarning("{} sound blocks cannot be read", iDamaged);
    }
    if (!archive.strMaterialError.empty())
    {
        LogWarning("Cannot read the sound material table: {}", archive.strMaterialError);
    }
}

} // namespace

// What the loading thread reads of a level or scene file.
struct SLevelLoad
{
    std::string strPath;
    bool bScene = false;
    // The parts are read in the background after the file.
    bool bPartsInBackground = false;
    std::optional<formats::CContainer> level;
    std::string strError;
    double dReadMilliseconds = 0.0;
    // Only for a scene.
    std::optional<toolkit::SSceneIndex> scene;
    std::string strSceneError;
    double dSceneMilliseconds = 0.0;
    // Only for a level.
    std::optional<toolkit::SLevelStructure> structure;
    toolkit::SLevelTriggers triggers;
    std::optional<toolkit::SLevelTree> tree;
    std::string strStructureError;
    double dStructureMilliseconds = 0.0;
    double dTreeMilliseconds = 0.0;
    // nullptr without texture files; then strTextureError says why.
    std::unique_ptr<toolkit::SLevelTextures> textures;
    std::string strTextureError;
    double dTextureMilliseconds = 0.0;
};

// What the loading thread reads of a sound archive.
struct SAudioLoad
{
    std::string strPath;
    std::optional<toolkit::SAudioFile> audio;
    std::string strError;
    double dMilliseconds = 0.0;
};

// What the loading thread reads of the archives of a level.
struct SLevelArchivesLoad
{
    // The archives the level wants and what changes for them.
    std::vector<std::filesystem::path> vecWanted;
    toolkit::SArchiveChange change;
    std::vector<toolkit::SAudioFile> vecArchives;
    // One line for each archive that cannot be read.
    std::vector<std::string> vecErrors;
    double dMilliseconds = 0.0;
};

// What the loading thread reads for other names or files of the textures.
struct STextureLoad
{
    std::string strPath;
    // The level whose materials name the textures, if it is read.
    std::optional<formats::CContainer> names;
    std::unique_ptr<toolkit::SLevelTextures> textures;
    std::string strError;
    double dMilliseconds = 0.0;
};

namespace
{

// Runs on the loading thread: the level or scene file. One step.
void ReadLevelFile(SLevelLoad& load, formats::CProgress& progress)
{
    progress.BeginStep("Reading the level");
    const CStopwatch readTime;
    load.level = toolkit::OpenLevel(toolkit::PathFromUtf8(load.strPath), load.strError, &progress);
    load.dReadMilliseconds = readTime.GetMilliseconds();
}

// Runs on a loading thread: the blocks the scene names or the tree of the
// placements of the level, and its textures. Two steps.
void ReadLevelParts(SLevelLoad& load, const formats::CContainer& level, formats::CProgress& progress)
{
    const std::filesystem::path path = toolkit::PathFromUtf8(load.strPath);
    const CStopwatch structureTime;
    if (load.bScene)
    {
        progress.BeginStep("Naming the scene blocks");
        load.scene = toolkit::ReadSceneIndex(level, path, load.strSceneError, &progress);
        load.dSceneMilliseconds = structureTime.GetMilliseconds();
    }
    else
    {
        progress.BeginStep("Reading the placements");
        progress.BeginPart("Joining the placements with their objects", 0);
        load.structure = toolkit::ReadLevelStructure(level, load.strStructureError);
        load.dStructureMilliseconds = structureTime.GetMilliseconds();
        if (load.structure)
        {
            progress.BeginPart("Building the tree of the placements", 0);
            const CStopwatch treeTime;
            load.tree = toolkit::BuildLevelTree(level, *load.structure);
            load.dTreeMilliseconds = treeTime.GetMilliseconds();
            progress.BeginPart("Reading the triggers", 0);
            load.triggers = toolkit::ReadLevelTriggers(*load.structure);
        }
    }
    if (progress.IsCanceled())
    {
        return;
    }

    progress.BeginStep("Reading the textures");
    const CStopwatch textureTime;
    load.textures = toolkit::LoadLevelTextures(path, level, load.strTextureError, &progress);
    load.dTextureMilliseconds = textureTime.GetMilliseconds();
}

} // namespace

CExplorer::CExplorer(CApplication& application)
    : m_config(application.GetConfig()), m_strBaseDirectory(application.GetBaseDirectory()),
      m_strLayoutFile(application.GetConfigDirectory() + "amber_explorer.ini"),
      m_strSoundCacheFile(m_strBaseDirectory + "soundcache.ae"), m_logPanel(*application.GetLogHistory())
{
}

CExplorer::~CExplorer()
{
    // Their tasks reach into the panels and the level, so the threads stop
    // before anything else goes; the rest goes by the order of the members.
    m_background.Stop();
    m_loader.Stop();
}

int CExplorer::Run(const std::string& strStartFile)
{
    if (!Initialize())
    {
        return 1;
    }
    if (!strStartFile.empty())
    {
        OpenFile(strStartFile);
    }
    m_bRunning = true;
    while (m_bRunning)
    {
        if (m_platform.GetWindow().IsMinimized())
        {
            SDL_WaitEventTimeout(nullptr, MINIMIZED_WAIT_MS);
        }
        ProcessEvents();
        if (m_bRunning && !m_platform.GetWindow().IsMinimized())
        {
            DrawFrame();
        }
    }
    return 0;
}

bool CExplorer::Initialize()
{
    ApplySettings();
    // Without sound the explorer still works; only the sounds stay silent.
    const SPlatformSettings platform{.strTitle = "Amber Explorer", .bGamepads = false, .bAudio = true};
    if (!m_platform.Start(m_config, platform, CRenderContext::PrepareWindow()) ||
        !m_renderContext.Create(m_platform.GetWindow().GetSdlWindow(), m_config.IsVSyncEnabled()))
    {
        return false;
    }
    // Shown under Help > System Info; the log has it only with the details.
    ui::LogHardware(ui::DescribeHardware(m_renderContext, &m_platform.GetAudio()), ELogLevel::LEVEL_DEBUG);

    if (!m_imgui.Start(m_platform.GetWindow(), m_strLayoutFile.c_str(), true))
    {
        return false;
    }
    // Before the first frame, which reads the layout file.
    RegisterSettings();
    LogDebug("Layout file '{}'", m_strLayoutFile);
    if (const ui::SFont font = ui::LoadMonospaceFont(); font.pFont != nullptr)
    {
        m_hexPanel.SetFont(font.pFont);
        LogInfo("Monospace font: {}", font.szPath);
    }
    else
    {
        LogWarning("No monospace font found, the hex view uses the interface font");
    }
    std::filesystem::path picturePath = toolkit::PathFromUtf8(m_strBaseDirectory + START_PICTURE);
    picturePath.make_preferred();
    if (std::string strError; m_startPicture.LoadPng(picturePath, strError))
    {
        LogDebug("Start picture '{}', {} x {}", toolkit::PathToUtf8(picturePath), m_startPicture.GetWidth(),
                 m_startPicture.GetHeight());
    }
    else
    {
        LogWarning("No picture for the Start panel: {} ({})", toolkit::PathToUtf8(picturePath), strError);
    }
    std::filesystem::path soundPath = toolkit::PathFromUtf8(m_strBaseDirectory + SOUND_PICTURE);
    soundPath.make_preferred();
    if (std::string strError; m_soundPicture.LoadPng(soundPath, strError))
    {
        m_levelPanel.SetSoundPicture(ToImGuiTexture(m_soundPicture));
    }
    else
    {
        LogWarning("No picture for the sound symbols, the Level panel draws its own: {} ({})",
                   toolkit::PathToUtf8(soundPath), strError);
    }
    return true;
}

void CExplorer::ProcessEvents()
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        m_imgui.ProcessEvent(event);
        if (event.type == SDL_EVENT_QUIT ||
            (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
             event.window.windowID == SDL_GetWindowID(m_platform.GetWindow().GetSdlWindow())))
        {
            m_bRunning = false;
        }
    }
}

void CExplorer::DrawFrame()
{
    m_platform.GetAudio().Update();
    m_imgui.BeginFrame();
    // Before the panels: a task that ends replaces what they show and frees
    // its textures, which must not be in this frame's drawing.
    m_loader.Update();
    m_background.Update();
    m_archiveLoader.Update();
    OpenChosenFile();

    SMenuState menu;
    menu.bFileOpen = m_level.has_value() || !m_sounds.IsEmpty();
    menu.pRecentFiles = &m_recentFiles.Get();
    menu.pPanels = &m_panels;
    HandleMenu(DrawMainMenuBar(menu));
    SStatus status;
    if (m_level)
    {
        status.strPath = m_strLevelPath;
        status.uEntries = m_level->GetEntries().size();
    }
    for (const toolkit::SAudioFile& archive : m_sounds.GetArchives())
    {
        status.vecAudioPaths.push_back(toolkit::PathToUtf8(archive.path));
    }
    status.uSounds = m_sounds.GetSoundCount();
    status.pBackground = &m_background;
    if (DrawStatusBar(status))
    {
        m_background.Cancel();
    }
    // After the menu and status bars, so that the dock space lies between them.
    DrawDockSpace(m_bResetLayout);
    m_bResetLayout = false;
    DrawPanels();
    DrawHelpWindows(m_renderContext, m_platform.GetAudio());
    if (m_options.Draw(m_config, m_platform.GetWindow().GetSdlWindow()))
    {
        ApplySettings();
    }

    int iWidth = 0;
    int iHeight = 0;
    m_platform.GetWindow().GetPixelSize(iWidth, iHeight);
    const ImVec4& background = ui::palette::WOOD_DEEP;
    ClearPicture(iWidth, iHeight, {background.x, background.y, background.z});
    m_imgui.EndFrame();
    m_renderContext.Present();
}

void CExplorer::DrawPanels()
{
    // Every frame, so that a sound that has finished ends with the panel closed.
    const SSoundPlayback playback = UpdatePlayback();
    if (m_panels.bEntries && m_entriesPanel.Draw(panel::ENTRIES, &m_panels.bEntries))
    {
        SelectEntryForProperties();
        ShowModelOfSelectedEntry(true);
    }
    if (m_panels.bTextures)
    {
        DockNextBeside(panel::ENTRIES);
        HandleTexturesRequest(m_texturesPanel.Draw(panel::TEXTURES, &m_panels.bTextures));
    }
    if (m_panels.bSounds)
    {
        if (m_bFocusSounds)
        {
            if (!ShowDockedTab(panel::SOUNDS))
            {
                ImGui::SetNextWindowFocus();
            }
            m_bFocusSounds = false;
        }
        DockNextBeside(panel::ENTRIES);
        const SSoundsRequest request = m_soundsPanel.Draw(panel::SOUNDS, &m_panels.bSounds, playback);
        if (request.bClicked)
        {
            // Another sound ends the one that plays.
            if (m_playingSound && m_playingSound != m_soundsPanel.GetSelected())
            {
                StopSound();
            }
            SelectSoundForProperties();
        }
        if (request.bStop)
        {
            StopSound();
        }
        if (request.bPlay)
        {
            SelectSoundForProperties();
            PlaySelectedSound();
        }
        if (request.seek && m_playingSound)
        {
            m_soundSource.Seek(*request.seek);
        }
    }
    if (m_panels.bStart)
    {
        if (m_bFocusStart)
        {
            ImGui::SetNextWindowFocus();
            m_bFocusStart = false;
        }
        DrawStartPanel();
    }
    m_texturePanel.Show(m_texturesPanel.GetSelected());
    if (m_panels.bTexture)
    {
        if (m_bFocusTexture)
        {
            // A panel that is not docked yet gets the focus instead.
            if (!ShowDockedTab(panel::TEXTURE))
            {
                ImGui::SetNextWindowFocus();
            }
            m_bFocusTexture = false;
        }
        DockNextBeside(panel::START);
        m_texturePanel.Draw(panel::TEXTURE, &m_panels.bTexture);
        // The first texture of a level takes the place of the Start panel.
        if (m_texturePanel.HasImage() && !m_bFirstViewShown)
        {
            m_bFirstViewShown = true;
            if (m_panels.bStart)
            {
                m_panels.bStart = false;
                LogDebug("Start panel closed for the first texture");
            }
        }
    }
    if (m_panels.bModel)
    {
        if (m_bFocusModel)
        {
            if (!ShowDockedTab(panel::MODEL))
            {
                ImGui::SetNextWindowFocus();
            }
            m_bFocusModel = false;
        }
        DockNextBeside(panel::START);
        m_modelPanel.Draw(panel::MODEL, &m_panels.bModel);
        if (m_modelPanel.HasModel() && !m_bFirstViewShown)
        {
            m_bFirstViewShown = true;
            if (m_panels.bStart)
            {
                m_panels.bStart = false;
                LogDebug("Start panel closed for the first model");
            }
        }
    }
    // A placement double-clicked in the tree; taken also while the panel is
    // closed, so that it does not fly later.
    const bool bFly = m_entriesPanel.TakeFlyRequest();
    if (m_panels.bLevel)
    {
        // Switched on in the View menu: comes to the front of its area.
        if (!m_bLevelShown)
        {
            ImGui::SetNextWindowFocus();
            LogDebug("Level panel shown");
        }
        DockNextBeside(panel::START);
        // A placement chosen in the tree is highlighted in the view, one clicked
        // in the view is selected in the tree.
        m_levelPanel.SetSelectedPlacement(m_entriesPanel.GetSelectedPlacement());
        if (bFly)
        {
            m_levelPanel.FlyToSelection();
        }
        const std::optional<SViewSelection> change = m_levelPanel.Draw(
            panel::LEVEL, &m_panels.bLevel, m_config.GetExplorer().bBackgroundLoading ? m_background : m_loader);
        if (change && change->placement && m_entriesPanel.SelectPlacement(*change->placement))
        {
            SelectEntryForProperties();
        }
        else if (change && !change->placement)
        {
            m_entriesPanel.ClearSelection();
            // A texture or a sound shown in the Properties stays.
            if (m_subject.eKind == SPropertiesSubject::EKind::ENTRY ||
                m_subject.eKind == SPropertiesSubject::EKind::PLACEMENT)
            {
                m_subject = {};
            }
        }
    }
    m_bLevelShown = m_panels.bLevel;
    if (m_panels.bHex)
    {
        // Switched on in the View menu: comes to the front of its area.
        if (!m_bHexShown)
        {
            ImGui::SetNextWindowFocus();
            LogDebug("Hex panel shown");
        }
        DockNextBeside(panel::START);
        m_hexPanel.Draw(panel::HEX, &m_panels.bHex, m_level ? &*m_level : nullptr, m_entriesPanel.GetSelected());
    }
    m_bHexShown = m_panels.bHex;
    if (m_panels.bProperties)
    {
        // The line spoken now, if the sound shown plays.
        std::optional<std::size_t> activeLine;
        if (m_playingSound && m_playingSound == m_subject.GetSound())
        {
            activeLine = formats::FindSubtitleLine(*m_sounds.GetSound(*m_playingSound), m_soundSource.GetPosition());
        }
        const SPropertiesLink link = m_propertiesPanel.Draw(
            panel::PROPERTIES, &m_panels.bProperties, m_subject,
            m_subject.eKind == SPropertiesSubject::EKind::TEXTURE ? m_texturePanel.GetImage() : nullptr, activeLine);
        if (link.entry && m_entriesPanel.SelectById(*link.entry))
        {
            SelectEntryForProperties();
            ShowModelOfSelectedEntry(true);
        }
        if (link.texture)
        {
            ShowTexture(*link.texture);
        }
        if (link.placement && m_entriesPanel.SelectPlacement(*link.placement))
        {
            SelectEntryForProperties();
        }
        if (link.sound)
        {
            ShowSound(*link.sound);
        }
    }
    m_logPanel.Update();
    if (m_panels.bLog)
    {
        m_logPanel.Draw(panel::LOG, &m_panels.bLog);
    }
}

// The first tab in the middle, a title page in the style of a dig site. The
// views of the entries open beside it.
void CExplorer::DrawStartPanel()
{
    if (ImGui::Begin(panel::START, &m_panels.bStart))
    {
        ImGui::Spacing();
        if (!m_startPicture.IsEmpty())
        {
            // The style holds the display scale since ApplyTheme.
            const float flSize = START_PICTURE_SIZE * ImGui::GetStyle().FontScaleDpi;
            CenterNext(flSize);
            ImGui::Image(ImTextureRef(ToImGuiTexture(m_startPicture)), ImVec2(flSize, flSize));
        }
        ImGui::Spacing();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.4F);
        CenteredText(ui::palette::AMBER, "Amber Explorer");
        ImGui::PopFont();
        CenteredText(ui::palette::TEXT_MUTED, "Site B, preserved in amber");
        ImGui::Spacing();
        ImGui::Spacing();

        // Number, word and meaning in three columns, the table centered.
        constexpr ImGuiTableFlags STEP_FLAGS = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings;
        float flWordWidth = 0.0F;
        float flMeaningWidth = 0.0F;
        for (const auto& step : START_STEPS)
        {
            flWordWidth = std::max(flWordWidth, ImGui::CalcTextSize(step[0]).x);
            flMeaningWidth = std::max(flMeaningWidth, ImGui::CalcTextSize(step[1]).x);
        }
        const float flTableWidth =
            ImGui::CalcTextSize("0").x + flWordWidth + flMeaningWidth + (ImGui::GetStyle().CellPadding.x * 6.0F);
        CenterNext(flTableWidth);
        if (ImGui::BeginTable("steps", 3, STEP_FLAGS, ImVec2(flTableWidth, 0.0F)))
        {
            for (std::size_t uStep = 0; uStep < START_STEPS.size(); ++uStep)
            {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextColored(ui::palette::AMBER, "%zu", uStep + 1);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(START_STEPS[uStep][0]);
                ImGui::TableNextColumn();
                ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", START_STEPS[uStep][1]);
            }
            ImGui::EndTable();
        }
        ImGui::Spacing();
        ImGui::Spacing();

        const char* szHint = "a .grf, .scn or .tpa file (Ctrl+O)";
        const float flRowWidth = ImGui::CalcTextSize("Open...").x + (ImGui::GetStyle().FramePadding.x * 2.0F) +
                                 ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize(szHint).x;
        CenterNext(flRowWidth);
        if (ImGui::Button("Open..."))
        {
            ShowOpenDialog();
        }
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", szHint);
    }
    ImGui::End();
}

// The recent files are stored in the layout file of Dear ImGui, in a section
// of their own:
//   [AmberRecentFiles][Data]
//   File=F:\TrespasserCD\as.GRF
void CExplorer::RegisterSettings()
{
    ImGuiSettingsHandler handler;
    handler.TypeName = SETTINGS_TYPE;
    handler.TypeHash = ImHashStr(SETTINGS_TYPE);
    handler.UserData = this;
    handler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler* pHandler, const char*) -> void*
    { return pHandler->UserData; };
    handler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler* pHandler, void*, const char* szLine)
    {
        const std::size_t uKeyLength = std::strlen(SETTINGS_FILE_KEY);
        if (std::strncmp(szLine, SETTINGS_FILE_KEY, uKeyLength) == 0)
        {
            static_cast<CExplorer*>(pHandler->UserData)->m_recentFiles.Append(szLine + uKeyLength);
        }
    };
    handler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler* pHandler, ImGuiTextBuffer* pBuffer)
    {
        pBuffer->appendf("[%s][Data]\n", pHandler->TypeName);
        for (const std::string& strPath : static_cast<CExplorer*>(pHandler->UserData)->m_recentFiles.Get())
        {
            pBuffer->appendf("%s%s\n", SETTINGS_FILE_KEY, strPath.c_str());
        }
        pBuffer->append("\n");
    };
    // Called once after the layout file was read.
    handler.ApplyAllFn = [](ImGuiContext*, ImGuiSettingsHandler* pHandler)
    {
        LogDebug("Loaded {} recent files from the layout file",
                 static_cast<CExplorer*>(pHandler->UserData)->m_recentFiles.Get().size());
    };
    ImGui::AddSettingsHandler(&handler);
}

void CExplorer::ApplySettings()
{
    const SExplorerSettings& settings = m_config.GetExplorer();
    SetDebugLogging(settings.bDebugMessages);
    m_platform.GetAudio().SetOutput(settings.strAudioDevice);
    m_platform.GetAudio().SetVolume(settings.flVolume);
    const auto Color = [](std::uint32_t uRgb)
    {
        const ImVec4 color = ui::palette::FromRgb(uRgb);
        return SVector3{color.x, color.y, color.z};
    };
    m_levelPanel.SetColors(
        {Color(settings.uHiddenColor), Color(settings.uTriggerColor), Color(settings.uSelectionColor)},
        ui::palette::FromRgb(settings.uTriggerLinkColor), ui::palette::FromRgb(settings.uSoundColor));
    m_levelPanel.SetCameraSettings(settings.camera);
    m_modelPanel.SetCameraSettings(settings.camera);
}

void CExplorer::HandleMenu(const SMenuRequest& request)
{
    if (request.bQuit)
    {
        m_bRunning = false;
        return;
    }
    if (request.bOptions)
    {
        m_options.Open(m_config);
    }
    // Files are neither opened nor closed while one is loading.
    if (m_loader.IsBusy())
    {
        return;
    }
    if (request.bOpen)
    {
        ShowOpenDialog();
    }
    if (!request.strRecentFile.empty())
    {
        OpenFile(request.strRecentFile);
    }
    if (request.bClose)
    {
        CloseLevel();
        CloseAudio();
    }
    if (request.bClearRecent)
    {
        LogDebug("Cleared the list of recent files");
        m_recentFiles.Clear();
        ImGui::MarkIniSettingsDirty();
    }
    if (request.bResetLayout)
    {
        // Closed panels come back, at their default place.
        const SPanelVisibility defaults;
        m_panels.bEntries = defaults.bEntries;
        m_panels.bTextures = defaults.bTextures;
        m_panels.bSounds = defaults.bSounds;
        m_panels.bStart = defaults.bStart;
        m_panels.bHex = defaults.bHex;
        m_panels.bProperties = defaults.bProperties;
        m_panels.bLog = defaults.bLog;
        m_bResetLayout = true;
        LogDebug("Layout reset requested");
    }
}

void CExplorer::ShowOpenDialog(EFileChoice eChoice)
{
    // Starts in the folder of the open file, else in the game data folder.
    std::string strStart = m_config.GetGameDataPath();
    if (!m_strLevelPath.empty())
    {
        strStart = toolkit::PathToUtf8(toolkit::FolderOf(toolkit::PathFromUtf8(m_strLevelPath)));
    }
    else if (!m_sounds.IsEmpty())
    {
        strStart = toolkit::PathToUtf8(toolkit::FolderOf(m_sounds.GetArchives().back().path));
    }
    // SDL takes what follows the last separator as the file name, so a
    // folder needs one at its end.
    if (!strStart.empty() && strStart.back() != '/' && strStart.back() != '\\')
    {
        strStart += static_cast<char>(std::filesystem::path::preferred_separator);
    }
    const std::array<SDL_DialogFileFilter, 2>& filters =
        eChoice == EFileChoice::NAMES ? LEVEL_FILTERS
                                      : (eChoice == EFileChoice::TEXTURES ? TEXTURE_FILTERS : FILE_FILTERS);
    m_eDialogChoice = eChoice;
    LogDebug("File dialog for {} opens in '{}'", filters[0].name, strStart);
    SDL_ShowOpenFileDialog(&CExplorer::OnFileChosen, this, m_platform.GetWindow().GetSdlWindow(), filters.data(),
                           static_cast<int>(filters.size()), strStart.empty() ? nullptr : strStart.c_str(), false);
}

void CExplorer::OnFileChosen(void* pUserData, const char* const* pFiles, int /*iFilter*/)
{
    auto* pExplorer = static_cast<CExplorer*>(pUserData);
    if (pFiles == nullptr)
    {
        LogError("File dialog failed: {}", SDL_GetError());
        return;
    }
    // An empty list means the dialog was cancelled.
    if (pFiles[0] == nullptr)
    {
        LogDebug("File dialog cancelled");
        return;
    }
    LogDebug("File dialog chose '{}'", pFiles[0]);
    const std::lock_guard<std::mutex> lock(pExplorer->m_chosenMutex);
    pExplorer->m_strChosenFile = pFiles[0];
}

void CExplorer::OpenChosenFile()
{
    // The choice waits until the running task is finished.
    if (m_loader.IsBusy())
    {
        return;
    }
    std::string strFile;
    {
        const std::lock_guard<std::mutex> lock(m_chosenMutex);
        strFile.swap(m_strChosenFile);
    }
    if (strFile.empty())
    {
        return;
    }
    switch (m_eDialogChoice)
    {
        case EFileChoice::OPEN:
            OpenFile(strFile);
            break;
        case EFileChoice::NAMES:
            UseNamesFrom(strFile);
            break;
        case EFileChoice::TEXTURES:
            UseTextureFilesFrom(strFile);
            break;
    }
}

void CExplorer::OpenFile(const std::string& strPath)
{
    if (formats::EqualsIgnoringCase(toolkit::PathToUtf8(toolkit::PathFromUtf8(strPath).extension()), ".tpa"))
    {
        OpenAudio(strPath);
    }
    else
    {
        OpenLevel(strPath);
    }
}

void CExplorer::OpenAudio(const std::string& strPath)
{
    auto load = std::make_shared<SAudioLoad>();
    load->strPath = strPath;
    m_loader.Start(
        toolkit::FileNameOf(strPath), 1,
        [load](formats::CProgress& progress)
        {
            progress.BeginStep("Reading the sound archive");
            const CStopwatch readTime;
            load->audio = toolkit::ReadAudioFile(toolkit::PathFromUtf8(load->strPath), load->strError, &progress);
            load->dMilliseconds = readTime.GetMilliseconds();
        },
        [this, load](bool bCanceled) { FinishOpenAudio(*load, bCanceled); });
}

void CExplorer::FinishOpenAudio(SAudioLoad& load, bool bCanceled)
{
    const std::string& strPath = load.strPath;
    if (bCanceled)
    {
        LogInfo("Opening '{}' canceled", strPath);
        return;
    }
    if (!load.audio)
    {
        LogError("Cannot open '{}': {}", strPath, load.strError);
        LogDebug("Removed '{}' from the recent files", strPath);
        m_recentFiles.Remove(strPath);
        ImGui::MarkIniSettingsDirty();
        return;
    }
    // Opened again, the archive replaces the one that may be playing.
    if (m_playingSound && m_playingSound->uArchive == m_sounds.FindArchive(load.audio->path))
    {
        StopSound();
    }
    // What the user opens stays open with the next level.
    std::erase_if(m_vecLevelArchives, [&strPath](const std::filesystem::path& path)
                  { return toolkit::IsSamePath(toolkit::PathToUtf8(path), strPath); });
    LogArchive(*load.audio);
    LogDebug("Read in {:.1f} ms", load.dMilliseconds);
    m_sounds.Add(std::move(*load.audio));
    m_recentFiles.Add(strPath);
    ImGui::MarkIniSettingsDirty();
    m_panels.bSounds = true;
    m_bFocusSounds = true;
    LoadSoundCache();
    CacheLevelSounds();
    UpdateSoundNames();
}

void CExplorer::StartLevelArchives()
{
    // The archives of the level before are not wanted any more.
    m_archiveLoader.Stop();
    LoadSoundCache();
    auto load = std::make_shared<SLevelArchivesLoad>();
    load->vecWanted =
        toolkit::FindLevelArchives(toolkit::PathFromUtf8(m_strLevelPath), m_config.GetExplorer().vecSoundArchives);
    load->change = toolkit::ChangeArchives(m_sounds, m_vecLevelArchives, load->vecWanted);
    LogDebug("Sound archives of the level: {}, {} to load, {} to close", load->vecWanted.size(),
             load->change.vecLoad.size(), load->change.vecClose.size());
    if (load->change.vecLoad.empty())
    {
        FinishLevelArchives(*load, false);
        return;
    }
    m_archiveLoader.Start(
        "the sound archives", load->change.vecLoad.size(),
        [load](formats::CProgress& progress)
        {
            const CStopwatch readTime;
            for (const std::filesystem::path& path : load->change.vecLoad)
            {
                progress.BeginStep("Reading a sound archive");
                std::string strError;
                if (auto archive = toolkit::ReadAudioFile(path, strError, &progress))
                {
                    load->vecArchives.push_back(std::move(*archive));
                }
                else
                {
                    load->vecErrors.push_back(std::format("'{}': {}", toolkit::PathToUtf8(path), strError));
                }
                if (progress.IsCanceled())
                {
                    return;
                }
            }
            load->dMilliseconds = readTime.GetMilliseconds();
        },
        [this, load](bool bCanceled) { FinishLevelArchives(*load, bCanceled); });
}

void CExplorer::FinishLevelArchives(SLevelArchivesLoad& load, bool bCanceled)
{
    if (bCanceled)
    {
        return;
    }
    for (const std::string& strError : load.vecErrors)
    {
        LogWarning("Cannot open the sound archive {}", strError);
    }
    if (!load.change.vecClose.empty())
    {
        DetachSounds();
        for (const std::filesystem::path& path : load.change.vecClose)
        {
            // The user may have opened it meanwhile, then it stays.
            if (std::erase(m_vecLevelArchives, path) != 0 && m_sounds.Remove(path))
            {
                LogInfo("Closed '{}'", toolkit::PathToUtf8(path));
            }
        }
    }
    for (toolkit::SAudioFile& archive : load.vecArchives)
    {
        // The user may have opened it meanwhile.
        if (!m_sounds.FindArchive(archive.path))
        {
            LogArchive(archive);
            m_vecLevelArchives.push_back(archive.path);
            m_sounds.Add(std::move(archive));
        }
    }
    if (!load.vecArchives.empty())
    {
        LogDebug("Read {} sound archives in {:.1f} ms", load.vecArchives.size(), load.dMilliseconds);
    }
    CacheLevelSounds();
    UpdateSoundNames();
}

void CExplorer::ClearLevelParts()
{
    m_propertiesPanel.SetScene(nullptr);
    m_scene.reset();
    m_propertiesPanel.SetStructure(nullptr, nullptr);
    m_levelPanel.SetStructure(nullptr, nullptr);
    m_structure.reset();
    m_triggers = {};
}

void CExplorer::ApplyScene(SLevelLoad& load)
{
    if (!load.bScene)
    {
        return;
    }
    if (!load.scene)
    {
        LogWarning("Cannot read the scene: {}", load.strSceneError);
        return;
    }
    m_scene = std::move(load.scene);
    std::string strHint;
    if (m_scene->placements)
    {
        LogInfo("Scene blocks named by '{}'", m_scene->strLevelPath);
    }
    else
    {
        LogInfo("Scene blocks without names: {}", m_scene->strLevelError);
        strHint = "Blocks without names: " + m_scene->strLevelError;
    }
    m_entriesPanel.SetScene(*m_scene, std::move(strHint));
    LogDebug("Scene read and named in {:.1f} ms: {} numbered blocks, {} groups", load.dSceneMilliseconds,
             m_scene->vecBlocks.size(), m_scene->vecGroups.size());
    m_propertiesPanel.SetScene(&*m_scene);
}

void CExplorer::ApplyStructure(SLevelLoad& load)
{
    if (load.bScene)
    {
        return;
    }
    if (!load.structure || !load.tree)
    {
        LogWarning("Cannot read the placements of the level: {}", load.strStructureError);
        m_entriesPanel.SetLevelTree(std::nullopt, "Cannot read the placements: " + load.strStructureError);
        return;
    }
    m_structure = std::move(load.structure);
    m_triggers = std::move(load.triggers);
    LogDebug("Level structure read in {:.1f} ms, tree of {} rows built in {:.1f} ms", load.dStructureMilliseconds,
             load.tree->vecNodes.size(), load.dTreeMilliseconds);
    LogInfo("Level has {} placements of {} objects and {} triggers", m_structure->vecPlacements.size(),
            m_structure->vecObjects.size(), m_triggers.vecTriggers.size());
    m_entriesPanel.SetLevelTree(std::move(load.tree), "");
    m_propertiesPanel.SetStructure(&*m_structure, &m_triggers);
    m_levelPanel.SetStructure(&*m_structure, &m_triggers);
}

void CExplorer::LoadSoundCache()
{
    if (m_soundCache)
    {
        return;
    }
    std::string strError;
    auto cache = toolkit::ReadSoundCache(toolkit::PathFromUtf8(m_strSoundCacheFile), strError);
    if (!cache)
    {
        LogWarning("Cannot read the sound cache '{}', it starts anew: {}", m_strSoundCacheFile, strError);
        cache.emplace();
    }
    const std::size_t uDropped = toolkit::DropChangedLevels(*cache);
    LogDebug("Sound cache '{}': {} levels, {} changed ones dropped", m_strSoundCacheFile, cache->vecLevels.size(),
             uDropped);
    m_soundCache = std::move(cache);
}

void CExplorer::CacheLevelSounds()
{
    // A scene holds no value tables.
    if (!m_level || m_sounds.IsEmpty() || !m_soundCache || IsSceneFile(toolkit::PathFromUtf8(m_strLevelPath)))
    {
        return;
    }
    auto level = toolkit::StampLevel(toolkit::PathFromUtf8(m_strLevelPath));
    if (!level)
    {
        LogWarning("Cannot find '{}' for the sound cache", m_strLevelPath);
        return;
    }
    std::string strError;
    if (!toolkit::AddLevelSoundNames(*m_level, level->strName, toolkit::CollectSoundIds(m_sounds.GetArchives()),
                                     toolkit::CollectMaterialIds(m_sounds.GetArchives()), level->names, strError))
    {
        LogWarning("Cannot read the value table for the sound names: {}", strError);
    }
    LogDebug("'{}' names {} sounds of {} archives", level->strName, level->names.sounds.size(),
             m_sounds.GetArchives().size());
    toolkit::AddToSoundCache(*m_soundCache, std::move(*level));
    if (!toolkit::WriteSoundCache(toolkit::PathFromUtf8(m_strSoundCacheFile), *m_soundCache, strError))
    {
        LogWarning("Cannot write the sound cache '{}': {}", m_strSoundCacheFile, strError);
    }
}

void CExplorer::UpdateSoundNames()
{
    if (m_sounds.IsEmpty() || !m_soundCache)
    {
        return;
    }
    m_soundNames = toolkit::MergeSoundCache(*m_soundCache);
    std::size_t uNamed = 0;
    for (const auto& [uSoundId, name] : m_soundNames->sounds)
    {
        uNamed += m_sounds.Find(uSoundId).size();
    }
    LogInfo("Names for {} of {} sounds from {} levels in the sound cache", uNamed, m_sounds.GetSoundCount(),
            m_soundCache->vecLevels.size());
    m_soundsPanel.SetSounds(&m_sounds, &*m_soundNames);
    m_propertiesPanel.SetSounds(&m_sounds, &*m_soundNames);
}

void CExplorer::CloseAudio()
{
    m_archiveLoader.Stop();
    m_vecLevelArchives.clear();
    if (m_sounds.IsEmpty())
    {
        return;
    }
    for (const toolkit::SAudioFile& archive : m_sounds.GetArchives())
    {
        LogInfo("Closed '{}'", toolkit::PathToUtf8(archive.path));
    }
    DetachSounds();
    m_sounds.Clear();
}

void CExplorer::DetachSounds()
{
    StopSound();
    m_soundsPanel.SetSounds(nullptr, nullptr);
    m_propertiesPanel.SetSounds(nullptr, nullptr);
    if (m_subject.eKind == SPropertiesSubject::EKind::SOUND)
    {
        m_subject = {};
    }
    m_soundNames.reset();
}

void CExplorer::PlaySelectedSound()
{
    const std::optional<toolkit::SSoundPlace> selected = m_soundsPanel.GetSelected();
    if (!selected || !m_sounds.Contains(*selected) || !m_sounds.GetSound(*selected) ||
        !m_platform.GetAudio().HasOutput())
    {
        return;
    }
    const formats::SSoundBlock& sound = *m_sounds.GetSound(*selected);
    std::string strError;
    const CStopwatch readTime;
    const auto samples = toolkit::ReadSamples(m_sounds.GetArchive(*selected), selected->uIndex, strError);
    if (!samples)
    {
        LogError("Cannot read sound {:08X}: {}", m_sounds.GetId(*selected), strError);
        return;
    }
    const double dReadMilliseconds = readTime.GetMilliseconds();
    // The source must let go of the last sound before the next one is loaded.
    m_soundSource.Stop();
    if (!m_soundBuffer.Load(*samples, sound.uSampleRate, sound.uChannels) || !m_soundSource.Play(m_soundBuffer))
    {
        m_playingSound.reset();
        return;
    }
    m_playingSound = selected;
    LogDebug("Playing sound {:08X}, {:.2f} s, read in {:.1f} ms", m_sounds.GetId(*selected), m_soundBuffer.GetLength(),
             dReadMilliseconds);
}

void CExplorer::StopSound()
{
    if (m_playingSound)
    {
        LogDebug("Stopped sound at {:.2f} s", m_soundSource.GetPosition());
    }
    m_soundSource.Stop();
    m_soundBuffer.Reset();
    m_playingSound.reset();
}

SSoundPlayback CExplorer::UpdatePlayback()
{
    if (m_playingSound && !m_soundSource.IsPlaying())
    {
        m_soundSource.Stop();
        m_soundBuffer.Reset();
        m_playingSound.reset();
    }
    SSoundPlayback playback;
    playback.sound = m_playingSound;
    playback.dPosition = m_soundSource.GetPosition();
    playback.dLength = m_soundBuffer.GetLength();
    playback.bAvailable = m_platform.GetAudio().HasOutput();
    return playback;
}

void CExplorer::OpenLevel(const std::string& strPath)
{
    auto load = std::make_shared<SLevelLoad>();
    load->strPath = strPath;
    load->bScene = IsSceneFile(toolkit::PathFromUtf8(strPath));
    load->bPartsInBackground = m_config.GetExplorer().bBackgroundLoading;
    // The parts of the open level are not needed any more.
    m_background.Abort();
    m_loader.Start(
        toolkit::FileNameOf(strPath), load->bPartsInBackground ? 1 : 3,
        [load](formats::CProgress& progress)
        {
            ReadLevelFile(*load, progress);
            if (!load->bPartsInBackground && load->level && !progress.IsCanceled())
            {
                ReadLevelParts(*load, *load->level, progress);
            }
        },
        [this, load](bool bCanceled) { FinishOpenLevel(load, bCanceled); });
}

void CExplorer::FinishOpenLevel(const std::shared_ptr<SLevelLoad>& pLoad, bool bCanceled)
{
    SLevelLoad& load = *pLoad;
    const std::string& strPath = load.strPath;
    if (bCanceled)
    {
        LogInfo("Opening '{}' canceled", strPath);
        return;
    }
    if (!load.level)
    {
        LogError("Cannot open '{}': {}", strPath, load.strError);
        // A file that cannot be opened is no help in the recent list.
        LogDebug("Removed '{}' from the recent files", strPath);
        m_recentFiles.Remove(strPath);
        ImGui::MarkIniSettingsDirty();
        return;
    }
    // The Level panel may have begun its view in the background meanwhile.
    m_background.Abort();
    m_level = std::move(load.level);
    m_strLevelPath = strPath;
    m_recentFiles.Add(strPath);
    ImGui::MarkIniSettingsDirty();
    const std::string strName = toolkit::FileNameOf(strPath);
    m_platform.GetWindow().SetTitle("Amber Explorer - " + strName);
    const CStopwatch listTime;
    m_entriesPanel.SetContainer(&*m_level, strName);
    m_propertiesPanel.SetContainer(&*m_level);
    // A sound stays the subject: it belongs to the audio archive.
    if (m_subject.eKind != SPropertiesSubject::EKind::SOUND)
    {
        m_subject = {};
    }
    LogDebug("Read, unpacked and parsed in {:.1f} ms, entry list built in {:.1f} ms", load.dReadMilliseconds,
             listTime.GetMilliseconds());
    LogInfo("Opened '{}': {} entries, {} names", strPath, m_level->GetEntries().size(), m_level->GetNames().size());
    ClearLevelParts();
    m_eParts = load.bPartsInBackground ? EPartsState::LOADING : EPartsState::READY;
    DetachTextures();
    m_nameSource.reset();
    m_strNameSourcePath.clear();
    m_textures.reset();
    m_bFirstViewShown = false;
    // A scene names no sounds; the archives that are open stay.
    if (!load.bScene)
    {
        StartLevelArchives();
    }
    if (load.bPartsInBackground)
    {
        StartLevelParts(pLoad);
    }
    else
    {
        ApplyLevelParts(load);
    }
}

void CExplorer::StartLevelParts(const std::shared_ptr<SLevelLoad>& load)
{
    if (!load->bScene)
    {
        m_entriesPanel.SetLevelTree(std::nullopt, "Loading the placements ...");
    }
    // The panels say that the textures are on their way.
    AttachTextures();
    // Stays as it is while the task runs: the explorer aborts it before it
    // opens or closes a file.
    const formats::CContainer* pLevel = &*m_level;
    m_background.Start(
        toolkit::FileNameOf(load->strPath), 2,
        [load, pLevel](formats::CProgress& progress) { ReadLevelParts(*load, *pLevel, progress); },
        [this, load](bool bCanceled) { FinishLevelParts(*load, bCanceled); });
}

void CExplorer::FinishLevelParts(SLevelLoad& load, bool bCanceled)
{
    if (bCanceled)
    {
        LogInfo("Loading the placements and textures of '{}' canceled", load.strPath);
        m_eParts = EPartsState::CANCELED;
        if (!load.bScene)
        {
            m_entriesPanel.SetLevelTree(std::nullopt, "Loading the placements was canceled");
        }
        AttachTextures();
        return;
    }
    m_eParts = EPartsState::READY;
    ApplyLevelParts(load);
}

void CExplorer::ApplyLevelParts(SLevelLoad& load)
{
    ApplyScene(load);
    ApplyStructure(load);
    m_textures = std::move(load.textures);
    if (!m_textures)
    {
        LogInfo("No textures: {}", load.strTextureError);
    }
    else
    {
        LogDebug("Texture files read, {}matched in {:.1f} ms", m_textures->files.bPacked ? "unpacked and " : "",
                 load.dTextureMilliseconds);
    }
    AttachTextures();
}

void CExplorer::UseNamesFrom(const std::string& strPath)
{
    if (!m_textures || !m_level)
    {
        return;
    }
    // The level view in the background reads the textures.
    m_background.Abort();
    auto load = std::make_shared<STextureLoad>();
    load->strPath = strPath;
    // Stays as it is while the task runs: the dialog keeps the user from
    // changing the textures.
    const toolkit::SLevelTextures* pTextures = m_textures.get();
    m_loader.Start(
        toolkit::FileNameOf(strPath), 2,
        [load, pTextures](formats::CProgress& progress)
        {
            const CStopwatch loadTime;
            progress.BeginStep("Reading the level with the names");
            load->names = toolkit::OpenLevel(toolkit::PathFromUtf8(load->strPath), load->strError, &progress);
            if (!load->names || progress.IsCanceled())
            {
                return;
            }
            progress.BeginStep("Matching the textures");
            load->textures = toolkit::MatchLevelTextures(pTextures->files, *load->names, &progress);
            load->dMilliseconds = loadTime.GetMilliseconds();
        },
        [this, load](bool bCanceled)
        {
            if (bCanceled)
            {
                LogInfo("Reading the names from '{}' canceled", load->strPath);
                return;
            }
            if (!load->names)
            {
                LogError("Cannot read the names from '{}': {}", load->strPath, load->strError);
                return;
            }
            DetachTextures();
            m_nameSource = std::move(load->names);
            m_strNameSourcePath = load->strPath;
            m_textures = std::move(load->textures);
            LogInfo("Texture names from '{}'", load->strPath);
            LogDebug("Read '{}' and matched the textures in {:.1f} ms", load->strPath, load->dMilliseconds);
            AttachTextures();
        });
}

void CExplorer::UseTextureFilesFrom(const std::string& strPath)
{
    if (!m_level)
    {
        return;
    }
    // The parts of the level in the background read the textures and their
    // names; they end here.
    m_background.Abort();
    m_eParts = EPartsState::READY;
    auto load = std::make_shared<STextureLoad>();
    load->strPath = strPath;
    // Both stay as they are while the task runs.
    const formats::CContainer* pNames = m_nameSource ? &*m_nameSource : &*m_level;
    m_loader.Start(
        toolkit::FileNameOf(strPath), 2,
        [load, pNames](formats::CProgress& progress)
        {
            const CStopwatch loadTime;
            progress.BeginStep("Reading the texture files");
            auto files = toolkit::LoadTextureFilesFrom(toolkit::PathFromUtf8(load->strPath), load->strError, &progress);
            if (!files || progress.IsCanceled())
            {
                return;
            }
            progress.BeginStep("Matching the textures");
            load->textures = toolkit::MatchLevelTextures(std::move(*files), *pNames, &progress);
            load->dMilliseconds = loadTime.GetMilliseconds();
        },
        [this, load](bool bCanceled)
        {
            if (bCanceled)
            {
                LogInfo("Reading the texture files '{}' canceled", load->strPath);
                return;
            }
            if (!load->textures)
            {
                LogError("Cannot read the texture files '{}': {}", load->strPath, load->strError);
                return;
            }
            DetachTextures();
            m_textures = std::move(load->textures);
            LogInfo("Texture files from '{}'", load->strPath);
            LogDebug("Texture files read, {}matched in {:.1f} ms", m_textures->files.bPacked ? "unpacked and " : "",
                     load->dMilliseconds);
            AttachTextures();
        });
}

void CExplorer::UpdateLevelPanel(const toolkit::SLevelTextures* pTextures)
{
    if (!m_level)
    {
        m_levelPanel.SetLevel(nullptr, "", nullptr, "");
    }
    else if (m_eParts == EPartsState::LOADING)
    {
        m_levelPanel.SetLevel(nullptr, "", nullptr, "Loading the textures ...");
    }
    else if (m_eParts == EPartsState::CANCELED)
    {
        m_levelPanel.SetLevel(nullptr, "", nullptr, "Loading the textures was canceled; open the file again");
    }
    else if (IsSceneFile(toolkit::PathFromUtf8(m_strLevelPath)))
    {
        m_levelPanel.SetLevel(nullptr, "", nullptr, "A scene file has no placements; open the .grf level beside it");
    }
    else
    {
        m_levelPanel.SetLevel(&*m_level, m_strLevelPath, pTextures, "");
    }
}

void CExplorer::DetachTextures()
{
    // A level view in the background reads the textures.
    m_background.Abort();
    m_modelPanel.SetLevel(m_level ? &*m_level : nullptr, nullptr);
    UpdateLevelPanel(nullptr);
    m_texturePanel.SetTextures(nullptr);
    m_texturesPanel.SetTextures(nullptr, {});
    m_propertiesPanel.SetTextures(nullptr);
    if (m_subject.eKind == SPropertiesSubject::EKind::TEXTURE)
    {
        m_subject = {};
    }
}

void CExplorer::AttachTextures()
{
    // The model shown gets the new textures.
    m_modelPanel.SetLevel(&*m_level, m_textures.get());
    ShowModelOfSelectedEntry(false);
    UpdateLevelPanel(m_textures.get());
    STexturesHint hint;
    if (!m_textures)
    {
        switch (m_eParts)
        {
            case EPartsState::READY:
                hint.eKind = STexturesHint::EKind::NO_FILES;
                break;
            case EPartsState::LOADING:
                hint.eKind = STexturesHint::EKind::LOADING;
                break;
            case EPartsState::CANCELED:
                hint.eKind = STexturesHint::EKind::CANCELED;
                break;
        }
        m_texturesPanel.SetTextures(nullptr, hint);
        return;
    }
    const toolkit::SLevelTextureList& list = m_textures->list;
    switch (list.eMatch)
    {
        case toolkit::ETextureMatch::MATCHED:
            break;
        case toolkit::ETextureMatch::NO_MATERIALS:
            LogInfo("The file has no materials to name the textures");
            hint.eKind = STexturesHint::EKind::NO_MATERIALS;
            break;
        case toolkit::ETextureMatch::NOT_MATCHED:
            LogWarning("The textures cannot be matched to the materials");
            hint.eKind = STexturesHint::EKind::NOT_MATCHED;
            break;
    }
    if (hint.eKind != STexturesHint::EKind::NONE)
    {
        if (const auto level = toolkit::FindLevelBeside(toolkit::PathFromUtf8(m_strLevelPath)))
        {
            // Not offered again once its names were tried.
            if (toolkit::PathToUtf8(*level) != m_strNameSourcePath)
            {
                hint.strLevelBeside = toolkit::PathToUtf8(level->filename());
            }
        }
    }
    LogInfo("Textures: {} images, {} named, from {}", list.vecTextures.size(), list.uNamed,
            m_textures->files.strPixelFile);
    m_texturesPanel.SetTextures(m_textures.get(), hint);
    m_texturePanel.SetTextures(m_textures.get());
    m_propertiesPanel.SetTextures(m_textures.get());
}

void CExplorer::HandleTexturesRequest(const STexturesRequest& request)
{
    if (request.bClicked)
    {
        SelectTextureForProperties();
        ShowTexturePanel();
    }
    if (request.bUseLevelBeside)
    {
        if (const auto level = toolkit::FindLevelBeside(toolkit::PathFromUtf8(m_strLevelPath)))
        {
            LogDebug("Names from the level beside requested");
            UseNamesFrom(toolkit::PathToUtf8(*level));
        }
    }
    if (request.bChooseLevel)
    {
        ShowOpenDialog(EFileChoice::NAMES);
    }
    if (request.bChooseTextureFiles)
    {
        ShowOpenDialog(EFileChoice::TEXTURES);
    }
}

void CExplorer::ShowTexturePanel()
{
    if (!m_panels.bTexture)
    {
        LogDebug("Texture panel shown");
    }
    m_panels.bTexture = true;
    m_bFocusTexture = true;
}

void CExplorer::ShowTexture(std::uint32_t uTextureId)
{
    if (m_texturesPanel.SelectById(uTextureId))
    {
        SelectTextureForProperties();
        ShowTexturePanel();
    }
}

void CExplorer::ShowModelOfSelectedEntry(bool bFront)
{
    const auto selected = m_entriesPanel.GetSelected();
    if (!selected || !m_modelPanel.Show(*selected) || !bFront)
    {
        return;
    }
    if (!m_panels.bModel)
    {
        LogDebug("Model panel shown");
    }
    m_panels.bModel = true;
    m_bFocusModel = true;
}

void CExplorer::SelectEntryForProperties()
{
    if (const auto placement = m_entriesPanel.GetSelectedPlacement())
    {
        m_subject = {SPropertiesSubject::EKind::PLACEMENT, *placement};
    }
    else if (const auto selected = m_entriesPanel.GetSelected())
    {
        m_subject = {SPropertiesSubject::EKind::ENTRY, *selected};
    }
}

void CExplorer::SelectSoundForProperties()
{
    if (const auto selected = m_soundsPanel.GetSelected())
    {
        m_subject = {SPropertiesSubject::EKind::SOUND, selected->uIndex, selected->uArchive};
    }
}

void CExplorer::ShowSound(std::uint32_t uSoundId)
{
    if (m_sounds.IsEmpty())
    {
        LogInfo("Open a sound archive (.tpa) to find sound {:08X}", uSoundId);
        return;
    }
    const auto places = m_sounds.Find(uSoundId);
    if (places.empty())
    {
        LogWarning("Sound {:08X} is in none of the {} open archives", uSoundId, m_sounds.GetArchives().size());
        return;
    }
    if (places.size() > 1)
    {
        LogInfo("Sound {:08X} is at {} places of the open archives, showing the first", uSoundId, places.size());
    }
    m_soundsPanel.Select(places.front());
    // Another sound ends the one that plays.
    if (m_playingSound && m_playingSound != m_soundsPanel.GetSelected())
    {
        StopSound();
    }
    m_panels.bSounds = true;
    m_bFocusSounds = true;
    SelectSoundForProperties();
}

void CExplorer::SelectTextureForProperties()
{
    if (const auto selected = m_texturesPanel.GetSelected())
    {
        m_subject = {SPropertiesSubject::EKind::TEXTURE, *selected};
    }
}

void CExplorer::CloseLevel()
{
    if (!m_level)
    {
        return;
    }
    m_background.Abort();
    m_eParts = EPartsState::READY;
    LogInfo("Closed '{}'", m_strLevelPath);
    m_entriesPanel.SetContainer(nullptr, "");
    m_propertiesPanel.SetTextures(nullptr);
    m_propertiesPanel.SetContainer(nullptr);
    ClearLevelParts();
    m_texturesPanel.SetTextures(nullptr, {});
    m_texturePanel.SetTextures(nullptr);
    m_modelPanel.SetLevel(nullptr, nullptr);
    m_levelPanel.SetLevel(nullptr, "", nullptr, "");
    m_textures.reset();
    m_nameSource.reset();
    m_strNameSourcePath.clear();
    m_level.reset();
    // A sound stays the subject: it belongs to the audio archive.
    if (m_subject.eKind != SPropertiesSubject::EKind::SOUND)
    {
        m_subject = {};
    }
    // Without a file the views have nothing to show: Start comes back in front.
    m_panels.bTexture = false;
    m_panels.bModel = false;
    m_panels.bStart = true;
    m_bFocusStart = true;
    LogDebug("Texture and Model panels closed, Start panel shown");
    m_strLevelPath.clear();
    m_platform.GetWindow().SetTitle("Amber Explorer");
}

} // namespace amber::explorer
