/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    config_test.cpp
 * Purpose: Tests of loading, creating and checking the configuration file.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/config.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <set>
#include <sstream>
#include <string>

using amber::tests::CTemporaryFolder;
using amber::tests::ReadText;
using amber::tests::WriteText;
using amber::toolkit::PathToUtf8;

namespace
{

// A file with this content, loaded into a new configuration.
bool LoadText(const CTemporaryFolder& folder, const std::string& strText, amber::CConfig& config)
{
    const std::filesystem::path path = folder.Get() / "amber.toml";
    WriteText(path, strText);
    return config.Load(PathToUtf8(path));
}

void CheckDefaults(const amber::CConfig& config)
{
    CHECK(config.GetGameDataPath().empty());
    CHECK(config.GetWindowWidth() == 1280);
    CHECK(config.GetWindowHeight() == 720);
    CHECK_FALSE(config.IsFullscreen());
    CHECK(config.IsVSyncEnabled());
    CHECK(config.GetViewer() == amber::SViewerSettings{});
    CHECK(config.GetSound() == amber::SSoundSettings{});
    CHECK(config.GetExplorer() == amber::SExplorerSettings{});
}

// The settings in the text as "section.key", without comments.
std::set<std::string> SettingNames(const std::string& strText)
{
    std::set<std::string> setNames;
    std::istringstream lines(strText);
    std::string strSection;
    for (std::string strLine; std::getline(lines, strLine);)
    {
        if (strLine.empty() || strLine[0] == '#')
        {
            continue;
        }
        if (strLine[0] == '[')
        {
            strSection = strLine.substr(1, strLine.find(']') - 1);
        }
        else if (const std::size_t uEqual = strLine.find(" = "); uEqual != std::string::npos)
        {
            setNames.insert(strSection + "." + strLine.substr(0, uEqual));
        }
    }
    return setNames;
}

} // namespace

TEST_CASE("a missing file is created with the default settings")
{
    const CTemporaryFolder folder("config_missing");
    const std::filesystem::path path = folder.Get() / "amber.toml";

    amber::CConfig config;
    CHECK(config.Load(PathToUtf8(path)));
    CheckDefaults(config);
    REQUIRE(std::filesystem::exists(path));
    const std::string strText = ReadText(path);
    CHECK(strText.find("[game]") != std::string::npos);
    CHECK(strText.find("[window]") != std::string::npos);
    CHECK(strText.find("[viewer]") != std::string::npos);
    CHECK(strText.find("[explorer]") == std::string::npos);
    // The explanations are in the example file only.
    CHECK(strText.find("data_path = ''") != std::string::npos);
    CHECK(strText.find("# Folder") == std::string::npos);

    // The created file loads again without a change.
    amber::CConfig again;
    CHECK(again.Load(PathToUtf8(path)));
    CheckDefaults(again);
}

TEST_CASE("valid values are taken over")
{
    const CTemporaryFolder folder("config_valid");
    amber::CConfig config;
    CHECK(LoadText(folder,
                   "[game]\ndata_path = 'C:\\Games\\Trespasser'\nprogram_path = 'D:\\t.exe'\n"
                   "[window]\nwidth = 1920\nheight = 1080\nfullscreen = true\nvsync = false\n",
                   config));
    CHECK(config.GetGameDataPath() == "C:\\Games\\Trespasser");
    CHECK(config.GetGameProgramPath() == "D:\\t.exe");
    CHECK(config.GetWindowWidth() == 1920);
    CHECK(config.GetWindowHeight() == 1080);
    CHECK(config.IsFullscreen());
    CHECK_FALSE(config.IsVSyncEnabled());
}

TEST_CASE("values of the wrong type or outside the range fall back to the default")
{
    const CTemporaryFolder folder("config_invalid");
    amber::CConfig config;
    // Single invalid values do not make the load fail.
    CHECK(LoadText(folder,
                   "[game]\ndata_path = 5\n"
                   "[window]\nwidth = \"wide\"\nheight = 100\nfullscreen = 1\nvsync = \"yes\"\n",
                   config));
    CheckDefaults(config);

    amber::CConfig tooLarge;
    CHECK(LoadText(folder, "[window]\nwidth = 99999\nheight = 479\n", tooLarge));
    CHECK(tooLarge.GetWindowWidth() == 1280);
    CHECK(tooLarge.GetWindowHeight() == 720);

    // The limits themselves are valid.
    amber::CConfig limits;
    CHECK(LoadText(folder, "[window]\nwidth = 640\nheight = 480\n", limits));
    CHECK(limits.GetWindowWidth() == 640);
    CHECK(limits.GetWindowHeight() == 480);
}

TEST_CASE("values which are not in the file keep their default")
{
    const CTemporaryFolder folder("config_partial");
    amber::CConfig config;
    CHECK(LoadText(folder, "[window]\nfullscreen = true\n", config));
    CHECK(config.IsFullscreen());
    CHECK(config.GetWindowWidth() == 1280);
    CHECK(config.GetGameDataPath().empty());
}

TEST_CASE("a file with a syntax error fails and leaves the defaults")
{
    const CTemporaryFolder folder("config_syntax");
    amber::CConfig config;
    CHECK_FALSE(LoadText(folder, "[window\nwidth = 1920\n", config));
    CheckDefaults(config);
}

TEST_CASE("a path with non-ASCII characters works")
{
    const CTemporaryFolder folder("config_umlaut");
    const std::filesystem::path subfolder = folder.Get() / std::filesystem::path(u8"K\u00FCche \u00E4\u00F6");
    std::filesystem::create_directories(subfolder);
    const std::filesystem::path path = subfolder / "amber.toml";

    amber::CConfig created;
    CHECK(created.Load(PathToUtf8(path)));
    CHECK(std::filesystem::exists(path));

    WriteText(path, "[window]\nwidth = 800\n");
    amber::CConfig config;
    CHECK(config.Load(PathToUtf8(path)));
    CHECK(config.GetWindowWidth() == 800);
}

TEST_CASE("a file in a folder which does not exist cannot be created")
{
    const CTemporaryFolder folder("config_nofolder");
    amber::CConfig config;
    CHECK_FALSE(config.Load(PathToUtf8(folder.Get() / "missing" / "amber.toml")));
    CheckDefaults(config);
}

TEST_CASE("the settings of the viewer are read")
{
    const CTemporaryFolder folder("config_viewer");
    const std::string strText =
        "[viewer]\ndebug_messages = true\nshow_fps = true\nshow_location = true\nmouse_factor = 2\n"
        "invert_mouse_y = true\nfly_speed = 40.5\nfield_of_view = 90\n";
    amber::CConfig config;
    CHECK(LoadText(folder, strText, config));
    const amber::SViewerSettings& viewer = config.GetViewer();
    CHECK(viewer.bDebugMessages);
    CHECK(viewer.bShowFps);
    CHECK(viewer.bShowLocation);
    CHECK(viewer.camera.flMouseFactor == doctest::Approx(2.0F));
    CHECK(viewer.camera.bInvertMouseY);
    CHECK(viewer.camera.flFlySpeed == doctest::Approx(40.5F));
    CHECK(viewer.camera.flFieldOfView == doctest::Approx(90.0F));

    // They do not count for the explorer.
    amber::CConfig explorer(amber::EProgram::EXPLORER);
    CHECK(LoadText(folder, strText, explorer));
    CheckDefaults(explorer);

    amber::CConfig invalid;
    CHECK(LoadText(folder,
                   "[viewer]\ndebug_messages = 1\nshow_fps = 60\nshow_location = 1\nmouse_factor = 0\ninvert_mouse_y = "
                   "'no'\nfly_speed = 501\n"
                   "field_of_view = 'wide'\n",
                   invalid));
    CheckDefaults(invalid);
}

TEST_CASE("the settings of the explorer are read")
{
    const CTemporaryFolder folder("config_explorer");
    amber::CConfig config(amber::EProgram::EXPLORER);
    CHECK(LoadText(folder,
                   "[explorer]\ndebug_messages = true\nbackground_loading = true\naudio_device = 'Speakers'\n"
                   "volume = 0.5\nsound_archives = ['C:\\a.tpa', 'b.tpa']\nhidden_color = '#102030'\ntrigger_color = "
                   "'#abcdef'\nmouse_factor = 2\n"
                   "invert_mouse_y = true\nfly_speed = 40.5\nfield_of_view = 90\n",
                   config));
    const amber::SExplorerSettings& explorer = config.GetExplorer();
    CHECK(explorer.bDebugMessages);
    CHECK(explorer.bBackgroundLoading);
    CHECK(explorer.strAudioDevice == "Speakers");
    CHECK(explorer.flVolume == doctest::Approx(0.5F));
    CHECK(explorer.vecSoundArchives == std::vector<std::string>{"C:\\a.tpa", "b.tpa"});
    CHECK(explorer.uHiddenColor == 0x102030U);
    CHECK(explorer.uTriggerColor == 0xABCDEFU);
    // Not in the file: the default.
    CHECK(explorer.uSelectionColor == amber::SExplorerSettings{}.uSelectionColor);
    CHECK(explorer.camera.flMouseFactor == doctest::Approx(2.0F));
    CHECK(explorer.camera.bInvertMouseY);
    CHECK(explorer.camera.flFlySpeed == doctest::Approx(40.5F));
    CHECK(explorer.camera.flFieldOfView == doctest::Approx(90.0F));

    // They do not count for the engine.
    amber::CConfig engine;
    CHECK(LoadText(folder, "[explorer]\nvolume = 0.5\n", engine));
    CheckDefaults(engine);
}

TEST_CASE("invalid settings of the explorer fall back to the default")
{
    const CTemporaryFolder folder("config_explorer_invalid");
    amber::CConfig config(amber::EProgram::EXPLORER);
    CHECK(LoadText(
        folder,
        "[explorer]\nvolume = 1.5\nsound_archives = ['a.tpa', 3]\nhidden_color = 'red'\ntrigger_color = '#12345G'\n"
        "selection_color = '#1234567'\nfield_of_view = 10\nfly_speed = 'fast'\n",
        config));
    CHECK(config.GetExplorer() == amber::SExplorerSettings{});
}

TEST_CASE("the settings of the sound are read, and wrong ones fall back to the default")
{
    const CTemporaryFolder folder("config_sound");
    amber::CConfig config;
    CHECK(LoadText(folder,
                   "[sound]\noutput = 'Speakers'\nvolume = 0.5\noriginal_panning = false\noriginal_cutoff = false\n"
                   "reverb = false\nsubtitles = false\n",
                   config));
    CHECK(config.GetSound() == amber::SSoundSettings{.strOutput = "Speakers",
                                                     .flVolume = 0.5F,
                                                     .bOriginalPanning = false,
                                                     .bOriginalCutoff = false,
                                                     .bReverb = false,
                                                     .bSubtitles = false});

    amber::CConfig wrong;
    CHECK(LoadText(folder,
                   "[sound]\noutput = 3\nvolume = 1.5\noriginal_panning = 1\noriginal_cutoff = 1\nreverb = 1\n"
                   "subtitles = 1\n",
                   wrong));
    CheckDefaults(wrong);
}

TEST_CASE("saved settings of the viewer and the sound load again unchanged")
{
    const CTemporaryFolder folder("config_save_viewer");
    amber::CConfig config;
    REQUIRE(LoadText(folder, "[game]\ndata_path = 'D:\\Game'\n[window]\nwidth = 1920\n", config));
    const amber::SViewerSettings viewer{
        .bDebugMessages = true,
        .bShowFps = true,
        .bShowLocation = true,
        .camera = {.flMouseFactor = 0.7F, .bInvertMouseY = true, .flFlySpeed = 33.3F, .flFieldOfView = 75.5F}};
    config.SetViewer(viewer);
    const amber::SSoundSettings sound{.strOutput = "Tom's \"USB\" headset",
                                      .flVolume = 0.25F,
                                      .bOriginalPanning = false,
                                      .bOriginalCutoff = false,
                                      .bReverb = false,
                                      .bSubtitles = false};
    config.SetSound(sound);
    config.SetVSync(false);
    REQUIRE(config.Save());

    amber::CConfig again;
    REQUIRE(again.Load(PathToUtf8(folder.Get() / "amber.toml")));
    CHECK(again.GetViewer() == viewer);
    CHECK(again.GetSound() == sound);
    CHECK_FALSE(again.IsVSyncEnabled());
    // What the viewer does not change stays.
    CHECK(again.GetGameDataPath() == "D:\\Game");
    CHECK(again.GetWindowWidth() == 1920);
}

TEST_CASE("saved settings of the explorer load again unchanged")
{
    const CTemporaryFolder folder("config_save");
    const std::filesystem::path path = folder.Get() / "amber_explorer.toml";
    amber::CConfig config(amber::EProgram::EXPLORER);
    REQUIRE(config.Load(PathToUtf8(path)));
    // A path with a quote needs the other kind of string.
    config.SetGameDataPath("D:\\Tom's Games\\Trespasser");
    amber::SExplorerSettings explorer;
    explorer.bDebugMessages = true;
    explorer.strAudioDevice = "Headset \"USB\"";
    explorer.flVolume = 0.25F;
    explorer.vecSoundArchives = {"D:\\Sounds\\Effects.tpa", "D:\\Tom's Sounds\\Stream.tpa"};
    explorer.uTriggerLinkColor = 0x00FF7F;
    explorer.uSoundColor = 0x123456;
    explorer.camera.flFieldOfView = 75.5F;
    config.SetExplorer(explorer);
    REQUIRE(config.Save());

    amber::CConfig again(amber::EProgram::EXPLORER);
    REQUIRE(again.Load(PathToUtf8(path)));
    CHECK(again.GetGameDataPath() == "D:\\Tom's Games\\Trespasser");
    CHECK(again.GetExplorer() == explorer);
    CHECK(again.GetWindowWidth() == 1280);
    CHECK(ReadText(path).find("trigger_link_color = '#00FF7F'") != std::string::npos);
    CHECK(ReadText(path).find("sound_color = '#123456'") != std::string::npos);
}

TEST_CASE("a missing file takes over the game folder of the other program")
{
    const CTemporaryFolder folder("config_take_over");
    const std::filesystem::path enginePath = folder.Get() / amber::GetConfigFileName(amber::EProgram::ENGINE);
    const std::filesystem::path explorerPath = folder.Get() / amber::GetConfigFileName(amber::EProgram::EXPLORER);
    const std::string strEngine = "[game]\ndata_path = 'D:\\Game'\n[window]\nwidth = 1920\nvsync = false\n";

    WriteText(enginePath, strEngine);
    amber::CConfig explorer(amber::EProgram::EXPLORER);
    CHECK(explorer.Load(PathToUtf8(explorerPath), PathToUtf8(enginePath)));
    CHECK(explorer.GetGameDataPath() == "D:\\Game");
    // Nothing else, and the other file stays as it is.
    CHECK(explorer.GetWindowWidth() == 1280);
    CHECK(explorer.IsVSyncEnabled());
    CHECK(ReadText(enginePath) == strEngine);

    // Only once: from then on its own file counts.
    WriteText(enginePath, "[game]\ndata_path = 'E:\\Other'\n");
    amber::CConfig again(amber::EProgram::EXPLORER);
    CHECK(again.Load(PathToUtf8(explorerPath), PathToUtf8(enginePath)));
    CHECK(again.GetGameDataPath() == "D:\\Game");

    // The other way round.
    std::filesystem::remove(enginePath);
    amber::CConfig engine;
    CHECK(engine.Load(PathToUtf8(enginePath), PathToUtf8(explorerPath)));
    CHECK(engine.GetGameDataPath() == "D:\\Game");

    // A broken file gives nothing, and the new one is still made.
    std::filesystem::remove(enginePath);
    WriteText(explorerPath, "[game\n");
    amber::CConfig unlucky;
    CHECK(unlucky.Load(PathToUtf8(enginePath), PathToUtf8(explorerPath)));
    CheckDefaults(unlucky);
    CHECK(std::filesystem::exists(enginePath));
}

TEST_CASE("the example files explain every setting with its default")
{
    for (const amber::EProgram eProgram : {amber::EProgram::ENGINE, amber::EProgram::EXPLORER})
    {
        const std::string strFile = amber::GetConfigFileName(eProgram);
        CAPTURE(strFile);
        // "amber.toml" is explained by "amber.example.toml".
        const std::string strExample = strFile.substr(0, strFile.find('.')) + ".example.toml";
        const std::filesystem::path example = amber::toolkit::PathFromUtf8(AMBER_RESOURCES) / strExample;
        REQUIRE(std::filesystem::exists(example));
        amber::CConfig config(eProgram);
        CHECK(config.Load(PathToUtf8(example)));
        CheckDefaults(config);

        // The same settings as a file the config writes itself.
        const CTemporaryFolder folder("config_example");
        const std::filesystem::path path = folder.Get() / strFile;
        amber::CConfig created(eProgram);
        REQUIRE(created.Load(PathToUtf8(path)));
        const std::string strWritten = ReadText(path);
        CHECK(SettingNames(strWritten).size() == 19);
        CHECK(SettingNames(ReadText(example)) == SettingNames(strWritten));
        CHECK(strWritten.find(strExample) != std::string::npos);
    }
}
