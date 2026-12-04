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
                   "[game]\ndata_path = 'C:\\Games\\Trespasser'\n"
                   "[window]\nwidth = 1920\nheight = 1080\nfullscreen = true\nvsync = false\n",
                   config));
    CHECK(config.GetGameDataPath() == "C:\\Games\\Trespasser");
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
