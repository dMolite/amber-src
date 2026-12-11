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
#include "menu.hpp"
#include "render/gl/gl_loader.hpp"
#include "status_bar.hpp"
#include "theme.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/level_tree.hpp"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <filesystem>
#include <utility>

namespace amber::explorer
{

namespace
{

// The shader version of the OpenGL context the window creates.
constexpr const char* GLSL_VERSION = "#version 460 core";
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
constexpr const char* START_PICTURE = "resources/amber-explorer.png";
constexpr float START_PICTURE_SIZE = 160.0F;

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

} // namespace

CExplorer::CExplorer(const CConfig& config, std::string strBaseDirectory, CLogHistory& logHistory)
    : m_config(config), m_strBaseDirectory(std::move(strBaseDirectory)),
      m_strLayoutFile(m_strBaseDirectory + "amber_explorer.ini"),
      m_strSoundCacheFile(m_strBaseDirectory + "soundcache.ae"), m_logPanel(logHistory)
{
}

CExplorer::~CExplorer()
{
    Shutdown();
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
        if (m_window.IsMinimized())
        {
            SDL_WaitEventTimeout(nullptr, MINIMIZED_WAIT_MS);
        }
        ProcessEvents();
        if (m_bRunning && !m_window.IsMinimized())
        {
            DrawFrame();
        }
    }
    return 0;
}

bool CExplorer::Initialize()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        LogError("SDL_Init failed: {}", SDL_GetError());
        return false;
    }
    m_bSdlStarted = true;
    // Without sound the explorer still works; only the sounds stay silent.
    m_bAudioStarted = SDL_InitSubSystem(SDL_INIT_AUDIO);
    if (!m_bAudioStarted)
    {
        LogWarning("No sound: {}", SDL_GetError());
    }
    if (!m_window.Create(m_config))
    {
        return false;
    }
    m_window.SetTitle("Amber Explorer");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    m_bImGuiStarted = true;
    RegisterSettings();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    io.IniFilename = m_strLayoutFile.c_str();
    if (!ImGui_ImplSDL3_InitForOpenGL(m_window.GetSdlWindow(), m_window.GetGlContext()) ||
        !ImGui_ImplOpenGL3_Init(GLSL_VERSION))
    {
        LogError("Dear ImGui cannot use the window");
        return false;
    }
    LogInfo("Dear ImGui {}", ImGui::GetVersion());

    const float flScale = SDL_GetWindowDisplayScale(m_window.GetSdlWindow());
    ApplyTheme(flScale > 0.0F ? flScale : 1.0F);
    LogDebug("Display scale {:.2f}, layout file '{}'", flScale, m_strLayoutFile);
    if (const SFont font = LoadInterfaceFont(); font.pFont != nullptr)
    {
        LogInfo("Interface font: {}", font.szPath);
    }
    else
    {
        // Added first, so that it stays the default before the monospace font.
        ImGui::GetIO().Fonts->AddFontDefault();
        LogWarning("No interface font found, using the built-in font of Dear ImGui");
    }
    if (const SFont font = LoadMonospaceFont(); font.pFont != nullptr)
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
    return true;
}

void CExplorer::Shutdown()
{
    // Before the window takes the OpenGL context with it.
    m_startPicture.Reset();
    m_texturePanel.Reset();
    m_modelPanel.Reset();
    m_levelPanel.Reset();
    // Before SDL_Quit; without a log line, as nothing may throw here.
    m_soundPlayer.Stop();
    m_playingSound.reset();
    if (m_bImGuiStarted)
    {
        // The backends report whether they were started, so this is safe after a
        // failed Initialize as well.
        if (ImGui::GetIO().BackendRendererUserData != nullptr)
        {
            ImGui_ImplOpenGL3_Shutdown();
        }
        if (ImGui::GetIO().BackendPlatformUserData != nullptr)
        {
            ImGui_ImplSDL3_Shutdown();
        }
        ImGui::DestroyContext();
        m_bImGuiStarted = false;
    }
    m_window.Destroy();
    if (m_bSdlStarted)
    {
        SDL_Quit();
        m_bSdlStarted = false;
    }
}

void CExplorer::ProcessEvents()
{
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        ImGui_ImplSDL3_ProcessEvent(&event);
        if (event.type == SDL_EVENT_QUIT || (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                                             event.window.windowID == SDL_GetWindowID(m_window.GetSdlWindow())))
        {
            m_bRunning = false;
        }
    }
}

void CExplorer::DrawFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    OpenChosenFile();

    SMenuState menu;
    menu.bFileOpen = m_level.has_value() || m_audio != nullptr;
    menu.pRecentFiles = &m_recentFiles.Get();
    menu.pPanels = &m_panels;
    HandleMenu(DrawMainMenuBar(menu));
    SStatus status;
    if (m_level)
    {
        status.strPath = m_strLevelPath;
        status.uEntries = m_level->GetEntries().size();
    }
    if (m_audio)
    {
        status.strAudioPath = m_strAudioPath;
        status.uSounds = m_audio->archive.vecEntries.size();
    }
    DrawStatusBar(status);
    // After the menu and status bars, so that the dock space lies between them.
    DrawDockSpace(m_bResetLayout);
    m_bResetLayout = false;
    DrawPanels();
    DrawAboutWindow();

    ImGui::Render();
    int iWidth = 0;
    int iHeight = 0;
    m_window.GetPixelSize(iWidth, iHeight);
    gl::Viewport(0, 0, iWidth, iHeight);
    const ImVec4& background = palette::WOOD_DEEP;
    gl::ClearColor(background.x, background.y, background.z, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    m_window.SwapBuffers();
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
            m_soundPlayer.Seek(*request.seek);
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
    if (m_panels.bLevel)
    {
        // Switched on in the View menu: comes to the front of its area.
        if (!m_bLevelShown)
        {
            ImGui::SetNextWindowFocus();
            LogDebug("Level panel shown");
        }
        DockNextBeside(panel::START);
        m_levelPanel.Draw(panel::LEVEL, &m_panels.bLevel);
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
        if (m_subject.eKind == SPropertiesSubject::EKind::SOUND && m_playingSound == m_subject.uIndex)
        {
            activeLine = formats::FindSubtitleLine(*m_audio->vecSounds[m_subject.uIndex], m_soundPlayer.GetPosition());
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
        if (m_startPicture.GetId() != 0)
        {
            // The style holds the display scale since ApplyTheme.
            const float flSize = START_PICTURE_SIZE * ImGui::GetStyle().FontScaleDpi;
            CenterNext(flSize);
            ImGui::Image(ImTextureRef(static_cast<ImTextureID>(m_startPicture.GetId())), ImVec2(flSize, flSize));
        }
        ImGui::Spacing();
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.4F);
        CenteredText(palette::AMBER, "Amber Explorer");
        ImGui::PopFont();
        CenteredText(palette::TEXT_MUTED, "Site B, preserved in amber");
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
                ImGui::TextColored(palette::AMBER, "%zu", uStep + 1);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(START_STEPS[uStep][0]);
                ImGui::TableNextColumn();
                ImGui::TextColored(palette::TEXT_MUTED, "%s", START_STEPS[uStep][1]);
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
        ImGui::TextColored(palette::TEXT_MUTED, "%s", szHint);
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

void CExplorer::HandleMenu(const SMenuRequest& request)
{
    if (request.bQuit)
    {
        m_bRunning = false;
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
    if (const std::string& strOpen = m_strLevelPath.empty() ? m_strAudioPath : m_strLevelPath; !strOpen.empty())
    {
        strStart = toolkit::PathToUtf8(toolkit::FolderOf(toolkit::PathFromUtf8(strOpen)));
    }
    const std::array<SDL_DialogFileFilter, 2>& filters =
        eChoice == EFileChoice::NAMES ? LEVEL_FILTERS
                                      : (eChoice == EFileChoice::TEXTURES ? TEXTURE_FILTERS : FILE_FILTERS);
    m_eDialogChoice = eChoice;
    LogDebug("File dialog for {} opens in '{}'", filters[0].name, strStart);
    SDL_ShowOpenFileDialog(&CExplorer::OnFileChosen, this, m_window.GetSdlWindow(), filters.data(),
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
    std::string strError;
    const CStopwatch readTime;
    auto audio = toolkit::ReadAudioFile(toolkit::PathFromUtf8(strPath), strError);
    if (!audio)
    {
        LogError("Cannot open '{}': {}", strPath, strError);
        LogDebug("Removed '{}' from the recent files", strPath);
        m_recentFiles.Remove(strPath);
        ImGui::MarkIniSettingsDirty();
        return;
    }
    CloseAudio();
    m_audio = std::make_unique<toolkit::SAudioFile>(std::move(*audio));
    m_strAudioPath = strPath;
    m_recentFiles.Add(strPath);
    ImGui::MarkIniSettingsDirty();
    const std::size_t uDamaged = static_cast<std::size_t>(
        std::count_if(m_audio->vecSounds.begin(), m_audio->vecSounds.end(), [](const auto& sound) { return !sound; }));
    LogInfo("Opened '{}': {} sounds, {} sound material records", strPath, m_audio->archive.vecEntries.size(),
            m_audio->vecMaterials.size());
    LogDebug("Read in {:.1f} ms", readTime.GetMilliseconds());
    if (uDamaged != 0)
    {
        LogWarning("{} sound blocks cannot be read", uDamaged);
    }
    if (!m_audio->strMaterialError.empty())
    {
        LogWarning("Cannot read the sound material table: {}", m_audio->strMaterialError);
    }
    m_panels.bSounds = true;
    m_bFocusSounds = true;
    LoadSoundCache();
    CacheLevelSounds();
    UpdateSoundNames();
}

void CExplorer::ReadScene()
{
    m_propertiesPanel.SetScene(nullptr);
    m_scene.reset();
    const std::filesystem::path path = toolkit::PathFromUtf8(m_strLevelPath);
    if (!IsSceneFile(path))
    {
        return;
    }
    std::string strError;
    const CStopwatch sceneTime;
    m_scene = toolkit::ReadSceneIndex(*m_level, path, strError);
    if (!m_scene)
    {
        LogWarning("Cannot read the scene: {}", strError);
        return;
    }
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
    LogDebug("Scene read and named in {:.1f} ms: {} numbered blocks, {} groups", sceneTime.GetMilliseconds(),
             m_scene->vecBlocks.size(), m_scene->vecGroups.size());
    m_propertiesPanel.SetScene(&*m_scene);
}

void CExplorer::ReadStructure()
{
    m_propertiesPanel.SetStructure(nullptr);
    m_structure.reset();
    if (IsSceneFile(toolkit::PathFromUtf8(m_strLevelPath)))
    {
        return;
    }
    std::string strError;
    const CStopwatch structureTime;
    m_structure = toolkit::ReadLevelStructure(*m_level, strError);
    if (!m_structure)
    {
        LogWarning("Cannot read the placements of the level: {}", strError);
        m_entriesPanel.SetLevelTree(std::nullopt, "Cannot read the placements: " + strError);
        return;
    }
    const double dReadMilliseconds = structureTime.GetMilliseconds();
    const CStopwatch treeTime;
    toolkit::SLevelTree tree = toolkit::BuildLevelTree(*m_level, *m_structure);
    LogDebug("Level structure read in {:.1f} ms, tree of {} rows built in {:.1f} ms", dReadMilliseconds,
             tree.vecNodes.size(), treeTime.GetMilliseconds());
    LogInfo("Level has {} placements of {} objects", m_structure->vecPlacements.size(), m_structure->vecObjects.size());
    m_entriesPanel.SetLevelTree(std::move(tree), "");
    m_propertiesPanel.SetStructure(&*m_structure);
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
    if (!m_level || !m_audio || !m_soundCache || m_scene)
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
    if (!toolkit::AddLevelSoundNames(*m_level, level->strName, toolkit::CollectSoundIds(*m_audio),
                                     toolkit::CollectMaterialIds(*m_audio), level->names, strError))
    {
        LogWarning("Cannot read the value table for the sound names: {}", strError);
    }
    LogDebug("'{}' names {} sounds of '{}'", level->strName, level->names.sounds.size(), m_strAudioPath);
    toolkit::AddToSoundCache(*m_soundCache, std::move(*level));
    if (!toolkit::WriteSoundCache(toolkit::PathFromUtf8(m_strSoundCacheFile), *m_soundCache, strError))
    {
        LogWarning("Cannot write the sound cache '{}': {}", m_strSoundCacheFile, strError);
    }
}

void CExplorer::UpdateSoundNames()
{
    if (!m_audio || !m_soundCache)
    {
        return;
    }
    m_soundNames = toolkit::MergeSoundCache(*m_soundCache);
    const std::size_t uNamed = static_cast<std::size_t>(std::count_if(
        m_audio->archive.vecEntries.begin(), m_audio->archive.vecEntries.end(),
        [this](const formats::SAudioEntry& entry) { return m_soundNames->sounds.contains(entry.uSoundId); }));
    LogInfo("Names for {} of {} sounds from {} levels in the sound cache", uNamed, m_audio->archive.vecEntries.size(),
            m_soundCache->vecLevels.size());
    m_soundsPanel.SetAudio(m_audio.get(), &*m_soundNames);
    m_propertiesPanel.SetAudio(m_audio.get(), &*m_soundNames);
}

void CExplorer::CloseAudio()
{
    if (!m_audio)
    {
        return;
    }
    LogInfo("Closed '{}'", m_strAudioPath);
    StopSound();
    m_soundsPanel.SetAudio(nullptr, nullptr);
    m_propertiesPanel.SetAudio(nullptr, nullptr);
    if (m_subject.eKind == SPropertiesSubject::EKind::SOUND)
    {
        m_subject = {};
    }
    m_soundNames.reset();
    m_audio.reset();
    m_strAudioPath.clear();
}

void CExplorer::PlaySelectedSound()
{
    const std::optional<std::size_t> selected = m_soundsPanel.GetSelected();
    if (!m_audio || !selected || !m_audio->vecSounds[*selected] || !m_bAudioStarted)
    {
        return;
    }
    const formats::SSoundBlock& sound = *m_audio->vecSounds[*selected];
    std::string strError;
    const CStopwatch decodeTime;
    const auto samples = formats::DecodeSamples(m_audio->vecData, sound, strError);
    if (!samples)
    {
        LogError("Cannot decode sound {:08X}: {}", m_audio->archive.vecEntries[*selected].uSoundId, strError);
        return;
    }
    const double dDecodeMilliseconds = decodeTime.GetMilliseconds();
    if (!m_soundPlayer.Play(*samples, sound.uSampleRate, sound.uChannels))
    {
        m_playingSound.reset();
        return;
    }
    m_playingSound = selected;
    LogDebug("Playing sound {:08X}, {:.2f} s, decoded in {:.1f} ms", m_audio->archive.vecEntries[*selected].uSoundId,
             m_soundPlayer.GetLength(), dDecodeMilliseconds);
}

void CExplorer::StopSound()
{
    if (m_playingSound)
    {
        LogDebug("Stopped sound at {:.2f} s", m_soundPlayer.GetPosition());
    }
    m_soundPlayer.Stop();
    m_playingSound.reset();
}

SSoundPlayback CExplorer::UpdatePlayback()
{
    if (m_playingSound && !m_soundPlayer.IsPlaying())
    {
        m_soundPlayer.Stop();
        m_playingSound.reset();
    }
    SSoundPlayback playback;
    playback.sound = m_playingSound;
    playback.dPosition = m_soundPlayer.GetPosition();
    playback.dLength = m_soundPlayer.GetLength();
    playback.bAvailable = m_bAudioStarted;
    return playback;
}

void CExplorer::OpenLevel(const std::string& strPath)
{
    std::string strError;
    const CStopwatch readTime;
    auto level = toolkit::OpenLevel(toolkit::PathFromUtf8(strPath), strError);
    const double dReadMilliseconds = readTime.GetMilliseconds();
    if (!level)
    {
        LogError("Cannot open '{}': {}", strPath, strError);
        // A file that cannot be opened is no help in the recent list.
        LogDebug("Removed '{}' from the recent files", strPath);
        m_recentFiles.Remove(strPath);
        ImGui::MarkIniSettingsDirty();
        return;
    }
    m_level = std::move(level);
    m_strLevelPath = strPath;
    m_recentFiles.Add(strPath);
    ImGui::MarkIniSettingsDirty();
    const std::string strName = toolkit::PathToUtf8(toolkit::PathFromUtf8(strPath).filename());
    m_window.SetTitle("Amber Explorer - " + strName);
    const CStopwatch listTime;
    m_entriesPanel.SetContainer(&*m_level, strName);
    m_propertiesPanel.SetContainer(&*m_level);
    // A sound stays the subject: it belongs to the audio archive.
    if (m_subject.eKind != SPropertiesSubject::EKind::SOUND)
    {
        m_subject = {};
    }
    LogDebug("Read, unpacked and parsed in {:.1f} ms, entry list built in {:.1f} ms", dReadMilliseconds,
             listTime.GetMilliseconds());
    LogInfo("Opened '{}': {} entries, {} names", strPath, m_level->GetEntries().size(), m_level->GetNames().size());
    ReadScene();
    ReadStructure();
    LoadTextures(strPath);
    m_bFirstViewShown = false;
    // With an archive open, the level names its sounds right away.
    if (m_audio)
    {
        CacheLevelSounds();
        UpdateSoundNames();
    }
}

// The texture files lie beside a .grf level; a .scn has none.
void CExplorer::LoadTextures(const std::string& strPath)
{
    DetachTextures();
    m_nameSource.reset();
    m_strNameSourcePath.clear();
    std::string strError;
    const CStopwatch loadTime;
    m_textures = toolkit::LoadLevelTextures(toolkit::PathFromUtf8(strPath), *m_level, strError);
    if (!m_textures)
    {
        LogInfo("No textures: {}", strError);
    }
    else
    {
        LogDebug("Texture files read, unpacked and matched in {:.1f} ms", loadTime.GetMilliseconds());
    }
    AttachTextures();
}

void CExplorer::UseNamesFrom(const std::string& strPath)
{
    if (!m_textures || !m_level)
    {
        return;
    }
    std::string strError;
    const CStopwatch loadTime;
    auto names = toolkit::OpenLevel(toolkit::PathFromUtf8(strPath), strError);
    if (!names)
    {
        LogError("Cannot read the names from '{}': {}", strPath, strError);
        return;
    }
    DetachTextures();
    m_nameSource = std::move(names);
    m_strNameSourcePath = strPath;
    m_textures = toolkit::MatchLevelTextures(std::move(m_textures->files), *m_nameSource);
    LogInfo("Texture names from '{}'", strPath);
    LogDebug("Read '{}' and matched the textures in {:.1f} ms", strPath, loadTime.GetMilliseconds());
    AttachTextures();
}

void CExplorer::UseTextureFilesFrom(const std::string& strPath)
{
    if (!m_level)
    {
        return;
    }
    std::string strError;
    const CStopwatch loadTime;
    auto files = toolkit::LoadTextureFilesFrom(toolkit::PathFromUtf8(strPath), strError);
    if (!files)
    {
        LogError("Cannot read the texture files '{}': {}", strPath, strError);
        return;
    }
    DetachTextures();
    m_textures = toolkit::MatchLevelTextures(std::move(*files), m_nameSource ? *m_nameSource : *m_level);
    LogInfo("Texture files from '{}'", strPath);
    LogDebug("Texture files read, unpacked and matched in {:.1f} ms", loadTime.GetMilliseconds());
    AttachTextures();
}

void CExplorer::UpdateLevelPanel(const toolkit::SLevelTextures* pTextures)
{
    if (!m_level)
    {
        m_levelPanel.SetLevel(nullptr, "", nullptr, "");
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
        hint.eKind = STexturesHint::EKind::NO_FILES;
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
    LogInfo("Textures: {} images, {} named", list.vecTextures.size(), list.uNamed);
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
        m_subject = {SPropertiesSubject::EKind::SOUND, *selected};
    }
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
    LogInfo("Closed '{}'", m_strLevelPath);
    m_entriesPanel.SetContainer(nullptr, "");
    m_propertiesPanel.SetTextures(nullptr);
    m_propertiesPanel.SetContainer(nullptr);
    m_propertiesPanel.SetScene(nullptr);
    m_scene.reset();
    m_propertiesPanel.SetStructure(nullptr);
    m_structure.reset();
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
    m_window.SetTitle("Amber Explorer");
}

} // namespace amber::explorer
