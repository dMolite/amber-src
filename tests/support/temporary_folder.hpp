/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    temporary_folder.hpp
 * Purpose: A new empty folder for a test, removed again at its end. Tests never
 *          write next to the program or into the settings of the user.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace amber::tests
{

class CTemporaryFolder
{
public:
    // strName is part of the path, so that tests which run in parallel do not
    // share a folder.
    explicit CTemporaryFolder(const std::string& strName)
        : m_path(std::filesystem::temp_directory_path() / ("amber_test_" + strName))
    {
        Remove();
        std::filesystem::create_directories(m_path);
    }

    ~CTemporaryFolder()
    {
        Remove();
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
    void Remove() const
    {
        std::error_code error;
        std::filesystem::remove_all(m_path, error);
    }

    std::filesystem::path m_path;
};

// The path as UTF-8, which is what the engine takes.
inline std::string ToUtf8(const std::filesystem::path& path)
{
    const std::u8string strUtf8 = path.u8string();
    return std::string(strUtf8.begin(), strUtf8.end());
}

inline void WriteText(const std::filesystem::path& path, const std::string& strText)
{
    std::ofstream file(path, std::ios::binary);
    file << strText;
}

inline std::string ReadText(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

} // namespace amber::tests
