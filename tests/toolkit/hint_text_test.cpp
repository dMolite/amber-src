/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hint_text_test.cpp
 * Purpose: Tests of finding the texts of the hints.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/hint_text.hpp"

#include "support/program_file.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <vector>

using amber::tests::CTemporaryFolder;
using amber::tests::MakeProgram;
using amber::toolkit::FindGamePrograms;
using amber::toolkit::ReadHintText;

TEST_CASE("the text of a hint comes from the program of the game")
{
    const CTemporaryFolder temporary("hints");
    const std::filesystem::path& folder = temporary.Get();
    std::string strError;
    REQUIRE(amber::toolkit::CreateFolders(folder / "data", strError));
    REQUIRE(amber::toolkit::CreateFolders(folder / "other", strError));
    REQUIRE(amber::toolkit::WriteWholeFile(folder / "Trespass.EXE", MakeProgram(18100, u"First"), strError));
    REQUIRE(amber::toolkit::WriteWholeFile(folder / "TPassP6.exe", MakeProgram(18101, u"Second"), strError));
    REQUIRE(amber::toolkit::WriteWholeFile(folder / "Setup.exe", MakeProgram(18102, u"Third"), strError));

    // In the folder above the level, trespass.exe first, and no foreign ones.
    const auto vecPrograms = FindGamePrograms(folder / "data" / "be.grf", {}, {});
    REQUIRE(vecPrograms.size() == 2);
    CHECK(vecPrograms[0].filename() == "Trespass.EXE");
    CHECK(ReadHintText(vecPrograms, 100) == "First");
    CHECK(ReadHintText(vecPrograms, 101) == "Second");
    CHECK_FALSE(ReadHintText(vecPrograms, 102).has_value());
    CHECK_FALSE(ReadHintText(vecPrograms, -1).has_value());
    CHECK_FALSE(ReadHintText(vecPrograms, 1000).has_value());

    // The folder of the game counts too, and a program that is set alone.
    CHECK(ReadHintText(FindGamePrograms(folder / "other" / "x" / "be.grf", folder, {}), 100) == "First");
    CHECK(ReadHintText(FindGamePrograms(folder / "data" / "be.grf", {}, folder / "Setup.exe"), 102) == "Third");
    CHECK_FALSE(ReadHintText({folder / "missing.exe"}, 100).has_value());
}
