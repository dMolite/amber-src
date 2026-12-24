/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    files_test.cpp
 * Purpose: Tests of reading, writing and finding files in a temporary folder.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/temporary_folder.hpp"
#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

using amber::tests::CTemporaryFolder;
using amber::toolkit::EFolderState;

TEST_CASE("folder states from missing to content")
{
    const CTemporaryFolder temporary("files_state");
    const std::filesystem::path folder = temporary.Get() / "out";
    std::string strError;
    CHECK(amber::toolkit::GetFolderState(folder, strError) == EFolderState::MISSING);

    REQUIRE(amber::toolkit::CreateFolders(folder / "sub", strError));
    CHECK(amber::toolkit::GetFolderState(folder / "sub", strError) == EFolderState::EMPTY);
    CHECK(amber::toolkit::GetFolderState(folder, strError) == EFolderState::HAS_CONTENT);

    REQUIRE(amber::toolkit::WriteTextFile(folder / "file.txt", "text", strError));
    CHECK(amber::toolkit::GetFolderState(folder / "file.txt", strError) == EFolderState::NOT_A_FOLDER);
}

TEST_CASE("written files are read back unchanged")
{
    const CTemporaryFolder temporary("files_roundtrip");
    std::string strError;
    REQUIRE(amber::toolkit::CreateFolders(temporary.Get(), strError));
    const std::vector<std::uint8_t> vecData = {0, 1, 2, 255, 10, 13};
    REQUIRE(amber::toolkit::WriteWholeFile(temporary.Get() / "data.bin", vecData, strError));
    const auto read = amber::toolkit::ReadWholeFile(temporary.Get() / "data.bin");
    REQUIRE(read.has_value());
    CHECK(*read == vecData);
    CHECK_FALSE(amber::toolkit::ReadWholeFile(temporary.Get() / "missing.bin").has_value());
}

TEST_CASE("a file is read in pieces with its progress and stops when canceled")
{
    const CTemporaryFolder temporary("files_progress");
    std::string strError;
    REQUIRE(amber::toolkit::CreateFolders(temporary.Get(), strError));
    // More than one piece.
    std::vector<std::uint8_t> vecData(3U * 1024U * 1024U + 7U);
    for (std::size_t i = 0; i < vecData.size(); ++i)
    {
        vecData[i] = static_cast<std::uint8_t>(i * 7U);
    }
    REQUIRE(amber::toolkit::WriteWholeFile(temporary.Get() / "large.bin", vecData, strError));

    amber::formats::CProgress progress;
    progress.Start(1);
    progress.BeginStep("Reading");
    const auto read = amber::toolkit::ReadWholeFile(temporary.Get() / "large.bin", &progress);
    REQUIRE(read.has_value());
    CHECK(*read == vecData);
    const amber::formats::SProgressState state = progress.GetState();
    CHECK(state.strPart == "Reading large.bin");
    CHECK(state.uTotal == vecData.size());
    CHECK(state.uDone == vecData.size());

    progress.Cancel();
    CHECK_FALSE(amber::toolkit::ReadWholeFile(temporary.Get() / "large.bin", &progress).has_value());
}

TEST_CASE("files are found whatever the case of their names")
{
    const CTemporaryFolder temporary("files_case");
    std::string strError;
    REQUIRE(amber::toolkit::CreateFolders(temporary.Get(), strError));
    REQUIRE(amber::toolkit::WriteTextFile(temporary.Get() / "AS-130.PID", "", strError));
    const auto found = amber::toolkit::FindFileIgnoringCase(temporary.Get(), "as-130.pid");
    REQUIRE(found.has_value());
    CHECK(found->filename() == "AS-130.PID");
    CHECK_FALSE(amber::toolkit::FindFileIgnoringCase(temporary.Get(), "as-130.spz").has_value());
}

TEST_CASE("files with an extension are found in order whatever their case")
{
    const CTemporaryFolder temporary("files_extension");
    std::string strError;
    REQUIRE(amber::toolkit::CreateFolders(temporary.Get() / "sub.grf", strError));
    for (const char* pszName : {"lab.GRF", "be.grf", "Jr.Grf", "be.scn", "grf"})
    {
        REQUIRE(amber::toolkit::WriteTextFile(temporary.Get() / pszName, "", strError));
    }
    const std::vector<std::filesystem::path> vecFound = amber::toolkit::FindFilesWithExtension(temporary.Get(), ".grf");
    REQUIRE(vecFound.size() == 3);
    CHECK(vecFound[0].filename() == "be.grf");
    CHECK(vecFound[1].filename() == "Jr.Grf");
    CHECK(vecFound[2].filename() == "lab.GRF");
    CHECK(amber::toolkit::FindFilesWithExtension(temporary.Get() / "missing", ".grf").empty());
}

TEST_CASE("parts of a file are read on their own")
{
    const CTemporaryFolder temporary("files_parts");
    std::string strError;
    REQUIRE(amber::toolkit::WriteTextFile(temporary.Get() / "part.bin", "abcdef", strError));
    amber::toolkit::CFileReader file;
    CHECK_FALSE(file.Open(temporary.Get() / "missing.bin"));
    CHECK(file.GetSize() == 0);
    REQUIRE(file.Open(temporary.Get() / "part.bin"));
    CHECK(file.GetSize() == 6);
    CHECK(file.Read(4, 2) == std::vector<std::uint8_t>{'e', 'f'});
    CHECK(file.Read(1, 3) == std::vector<std::uint8_t>{'b', 'c', 'd'});
    CHECK(file.Read(6, 0) == std::vector<std::uint8_t>{});
    // A part that is not in the file does not disturb the next one.
    CHECK_FALSE(file.Read(5, 2));
    CHECK_FALSE(file.Read(7, 0));
    CHECK(file.Read(0, 1) == std::vector<std::uint8_t>{'a'});
}

TEST_CASE("UTF-8 paths keep their characters both ways")
{
    const std::string strPath = "Spielstände/Jurassic Park/Größe.grf";
    CHECK(amber::toolkit::PathToUtf8(amber::toolkit::PathFromUtf8(strPath)) == strPath);
    CHECK(amber::toolkit::PathToUtf8(amber::toolkit::PathFromUtf8(strPath).filename()) == "Größe.grf");
}

TEST_CASE("folder of a file without folder is the current one")
{
    CHECK(amber::toolkit::FolderOf("as.grf") == ".");
    CHECK(amber::toolkit::FolderOf(std::filesystem::path("data") / "as.grf") == "data");
}
