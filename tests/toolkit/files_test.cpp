/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    files_test.cpp
 * Purpose: Tests of reading, writing and finding files in a temporary folder.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/files.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace
{

// A new empty folder that is removed again at the end of the test.
class CTemporaryFolder
{
public:
    CTemporaryFolder() : m_path(std::filesystem::temp_directory_path() / "amber_files_test")
    {
        std::error_code error;
        std::filesystem::remove_all(m_path, error);
    }

    ~CTemporaryFolder()
    {
        std::error_code error;
        std::filesystem::remove_all(m_path, error);
    }

    CTemporaryFolder(const CTemporaryFolder&) = delete;
    CTemporaryFolder& operator=(const CTemporaryFolder&) = delete;
    CTemporaryFolder(CTemporaryFolder&&) = delete;
    CTemporaryFolder& operator=(CTemporaryFolder&&) = delete;

    const std::filesystem::path& Get() const
    {
        return m_path;
    }

private:
    std::filesystem::path m_path;
};

} // namespace

using amber::toolkit::EFolderState;

TEST_CASE("folder states from missing to content")
{
    const CTemporaryFolder temporary;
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
    const CTemporaryFolder temporary;
    std::string strError;
    REQUIRE(amber::toolkit::CreateFolders(temporary.Get(), strError));
    const std::vector<std::uint8_t> vecData = {0, 1, 2, 255, 10, 13};
    REQUIRE(amber::toolkit::WriteWholeFile(temporary.Get() / "data.bin", vecData, strError));
    const auto read = amber::toolkit::ReadWholeFile(temporary.Get() / "data.bin");
    REQUIRE(read.has_value());
    CHECK(*read == vecData);
    CHECK_FALSE(amber::toolkit::ReadWholeFile(temporary.Get() / "missing.bin").has_value());
}

TEST_CASE("files are found whatever the case of their names")
{
    const CTemporaryFolder temporary;
    std::string strError;
    REQUIRE(amber::toolkit::CreateFolders(temporary.Get(), strError));
    REQUIRE(amber::toolkit::WriteTextFile(temporary.Get() / "AS-130.PID", "", strError));
    const auto found = amber::toolkit::FindFileIgnoringCase(temporary.Get(), "as-130.pid");
    REQUIRE(found.has_value());
    CHECK(found->filename() == "AS-130.PID");
    CHECK_FALSE(amber::toolkit::FindFileIgnoringCase(temporary.Get(), "as-130.spz").has_value());
}

TEST_CASE("folder of a file without folder is the current one")
{
    CHECK(amber::toolkit::FolderOf("as.grf") == ".");
    CHECK(amber::toolkit::FolderOf(std::filesystem::path("data") / "as.grf") == "data");
}
