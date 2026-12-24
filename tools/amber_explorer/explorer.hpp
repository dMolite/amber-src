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

#include "audio/sound_buffer.hpp"
#include "audio/sound_source.hpp"
#include "core/config.hpp"
#include "entries_panel.hpp"
#include "formats/container.hpp"
#include "hex_panel.hpp"
#include "layout.hpp"
#include "level_panel.hpp"
#include "loader.hpp"
#include "log_panel.hpp"
#include "model_panel.hpp"
#include "options_window.hpp"
#include "platform/application.hpp"
#include "platform/platform.hpp"
#include "properties_panel.hpp"
#include "render/render_context.hpp"
#include "render/texture.hpp"
#include "sounds_panel.hpp"
#include "texture_panel.hpp"
#include "textures_panel.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/recent_files.hpp"
#include "toolkit/scene_blocks.hpp"
#include "toolkit/sound_cache.hpp"
#include "toolkit/sound_collection.hpp"
#include "toolkit/sound_names.hpp"
#include "toolkit/textures.hpp"
#include "ui/imgui_layer.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace amber::explorer
{

struct SMenuRequest;
struct SLevelLoad;
struct SAudioLoad;
struct SLevelArchivesLoad;
struct STextureLoad;

class CExplorer
{
public:
    // The application must outlive the explorer, which changes and saves its
    // settings. It needs a log history, which the Log panel shows.
    explicit CExplorer(CApplication& application);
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
    void ProcessEvents();
    void DrawFrame();
    void DrawPanels();
    void DrawStartPanel();
    void HandleMenu(const SMenuRequest& request);
    // Puts the settings of m_config into effect, at the start and after each
    // change in the Options window.
    void ApplySettings();

    // What a file chosen in the dialog is for.
    enum class EFileChoice
    {
        OPEN,
        // A level whose materials name the textures.
        NAMES,
        // A texture directory (.pid) with its pixel data.
        TEXTURES,
    };

    // Shows the file dialog of the system; the choice arrives later through
    // OnFileChosen, possibly on another thread.
    void ShowOpenDialog(EFileChoice eChoice = EFileChoice::OPEN);
    static void OnFileChosen(void* pUserData, const char* const* pFiles, int iFilter);
    void OpenChosenFile();

    // Opens a level, or an audio archive by its ending (.tpa).
    void OpenFile(const std::string& strPath);
    // Reads the level on the loading thread; FinishOpenLevel takes it over.
    // With loading in the background only the file itself is read behind the
    // dialog, its parts follow in the background.
    void OpenLevel(const std::string& strPath);
    void FinishOpenLevel(const std::shared_ptr<SLevelLoad>& load, bool bCanceled);
    // The parts of the open level: its placements or scene blocks and its
    // textures, read in the background.
    void StartLevelParts(const std::shared_ptr<SLevelLoad>& load);
    void FinishLevelParts(SLevelLoad& load, bool bCanceled);
    void ApplyLevelParts(SLevelLoad& load);
    // Forgets the scene, the placements and the triggers of the open level.
    void ClearLevelParts();
    // Opens the archive beside the level and the archives that are open; the
    // names of its sounds come from the sound cache and the open level. Read on
    // the loading thread like a level.
    void OpenAudio(const std::string& strPath);
    void FinishOpenAudio(SAudioLoad& load, bool bCanceled);
    // Loads the archives of the open level in the background, those of the list
    // in the options or all beside it, and closes those of the last level.
    void StartLevelArchives();
    void FinishLevelArchives(SLevelArchivesLoad& load, bool bCanceled);
    void LoadSoundCache();
    // Takes over the scene with the names of its blocks when the file is a .scn.
    void ApplyScene(SLevelLoad& load);
    // Takes over how the placements of the level belong together and gives the
    // Entries panel the tree; nothing for a .scn.
    void ApplyStructure(SLevelLoad& load);
    // Puts the sounds the open level names into the sound cache, when a level
    // and an archive are open.
    void CacheLevelSounds();
    // Takes the names of the sounds from the sound cache.
    void UpdateSoundNames();
    void CloseAudio();
    // The panels let go of the archives before some are closed.
    void DetachSounds();
    // Decodes and plays the sound selected in the Sounds panel.
    void PlaySelectedSound();
    void StopSound();
    // What plays, for the panels; ends the playback that has finished.
    SSoundPlayback UpdatePlayback();
    // Takes the names of the textures from the materials of another level.
    void UseNamesFrom(const std::string& strPath);
    // Takes the textures from a texture directory chosen by the user.
    void UseTextureFilesFrom(const std::string& strPath);
    // The panels let go of the textures before they are replaced.
    void DetachTextures();
    // Gives the panels the textures of m_textures and says what is missing.
    void AttachTextures();
    void HandleTexturesRequest(const STexturesRequest& request);
    void CloseLevel();
    // Brings the Texture panel to the front, opening it if needed.
    void ShowTexturePanel();
    void ShowTexture(std::uint32_t uTextureId);
    // Selects the sound in the Sounds panel and shows its properties.
    void ShowSound(std::uint32_t uSoundId);
    // Shows the model of the object the selected entry belongs to, if there is
    // one. bFront brings the Model panel to the front, opening it if needed.
    void ShowModelOfSelectedEntry(bool bFront);
    // Hands the open level and pTextures (may be nullptr) to the Level panel.
    void UpdateLevelPanel(const toolkit::SLevelTextures* pTextures);
    // Make the selected entry or texture the subject of the Properties panel.
    void SelectEntryForProperties();
    void SelectTextureForProperties();
    void SelectSoundForProperties();

    // The members are destroyed in reverse order, so whatever needs SDL, the
    // window or the OpenGL context comes after them and goes first.
    CConfig& m_config;
    // SDL, sound and the window; first, so that it goes last.
    CPlatform m_platform;
    // After the platform, so that it goes before the window.
    CRenderContext m_renderContext;
    // Folder of the program, with trailing separator or empty.
    std::string m_strBaseDirectory;
    // Dear ImGui keeps the panel layout in this file; it must outlive the context.
    std::string m_strLayoutFile;
    // The sound cache of the user, in the folder of the program.
    std::string m_strSoundCacheFile;
    // The picture on the Start panel; empty if it could not be loaded.
    CTexture m_startPicture;
    // The loudspeaker at the triggers in the Level panel; empty if it could
    // not be loaded, then the panel draws a simple one.
    CTexture m_soundPicture;
    bool m_bRunning = false;
    // Before Dear ImGui, which writes them into the layout file when it stops.
    toolkit::CRecentFiles m_recentFiles;
    ui::CImGuiLayer m_imgui;
    SPanelVisibility m_panels;
    // Whether the Hex panel was drawn in the last frame.
    bool m_bHexShown = false;
    // Set when the Texture, Model or Start panel is to come to the front in
    // the next frame.
    bool m_bFocusTexture = false;
    bool m_bFocusModel = false;
    // Whether the Level panel was shown in the last frame.
    bool m_bLevelShown = false;
    bool m_bFocusStart = false;
    bool m_bFocusSounds = false;
    // The entry or texture chosen last, which the Properties panel describes.
    SPropertiesSubject m_subject;
    // Whether the open level has shown a texture or model yet; the first one
    // closes the Start panel.
    bool m_bFirstViewShown = false;
    CEntriesPanel m_entriesPanel;
    CTexturesPanel m_texturesPanel;
    CSoundsPanel m_soundsPanel;
    CTexturePanel m_texturePanel;
    CModelPanel m_modelPanel;
    CLevelPanel m_levelPanel;
    CHexPanel m_hexPanel;
    CPropertiesPanel m_propertiesPanel;
    CLogPanel m_logPanel;
    // Set by the View menu, the dock space builds the default layout again.
    bool m_bResetLayout = false;

    std::optional<formats::CContainer> m_level;
    // The texture files beside the level; nullptr if it has none.
    std::unique_ptr<toolkit::SLevelTextures> m_textures;
    // A level the user chose to name the textures, and its UTF-8 path.
    std::optional<formats::CContainer> m_nameSource;
    std::string m_strNameSourcePath;
    // UTF-8 path of the open level, empty if none is open.
    std::string m_strLevelPath;
    // The scene with the names of its blocks, when the open file is a .scn.
    std::optional<toolkit::SSceneIndex> m_scene;
    // How the placements of the open level belong together; none for a scene
    // or a level that cannot be read.
    std::optional<toolkit::SLevelStructure> m_structure;
    // The triggers of m_structure; empty without it.
    toolkit::SLevelTriggers m_triggers;

    // The open audio archives.
    toolkit::CSoundCollection m_sounds;
    // Those a level loaded; the next one closes them if it does not want them.
    std::vector<std::filesystem::path> m_vecLevelArchives;
    // The names that levels opened before gave, read when the first archive
    // opens; m_strSoundCacheFile keeps them.
    std::optional<toolkit::SSoundCache> m_soundCache;
    // The names of the sounds of m_sounds, from the sound cache.
    std::optional<toolkit::SSoundNames> m_soundNames;
    // The sound that plays, and after it, so that it goes first, its source.
    CSoundBuffer m_soundBuffer;
    CSoundSource m_soundSource;
    COptionsWindow m_options;
    // The sound that plays, in m_sounds.
    std::optional<toolkit::SSoundPlace> m_playingSound;

    // Filled by OnFileChosen, emptied by the frame loop.
    std::mutex m_chosenMutex;
    std::string m_strChosenFile;
    // What the open dialog is for; set before it is shown.
    EFileChoice m_eDialogChoice = EFileChoice::OPEN;

    // Where the parts of the open level stand.
    enum class EPartsState
    {
        READY,
        LOADING,
        CANCELED,
    };
    EPartsState m_eParts = EPartsState::READY;

    // Last, so that they are destroyed first and wait for their threads
    // before anything those threads read goes away.
    // Without a dialog; the status bar shows its task.
    CLoader m_background{false};
    // Reads the archives of the level; so short that only the log shows it.
    CLoader m_archiveLoader{false};
    CLoader m_loader;
};

} // namespace amber::explorer
