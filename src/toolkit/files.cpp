/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    files.cpp
 * Purpose: File helpers, see files.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/files.hpp"

#include "formats/text.hpp"

#include <fstream>
#include <iterator>
#include <system_error>

namespace amber::toolkit
{

std::filesystem::path PathFromUtf8(std::string_view strPath)
{
    return {std::u8string(strPath.begin(), strPath.end())};
}

std::filesystem::path FolderOf(const std::filesystem::path& file)
{
    std::filesystem::path folder = file.parent_path();
    return folder.empty() ? std::filesystem::path(".") : folder;
}

std::optional<std::vector<std::uint8_t>> ReadWholeFile(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return std::nullopt;
    }
    std::vector<std::uint8_t> vecData;
    vecData.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    if (file.bad())
    {
        return std::nullopt;
    }
    return vecData;
}

std::optional<std::filesystem::path> FindFileIgnoringCase(const std::filesystem::path& folder,
                                                          std::string_view strFileName)
{
    const std::filesystem::path searched = folder.empty() ? std::filesystem::path(".") : folder;
    const std::string strWanted = formats::ToLower(strFileName);
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(searched, error))
    {
        const std::u8string strName = entry.path().filename().u8string();
        if (formats::ToLower(std::string_view(reinterpret_cast<const char*>(strName.data()), strName.size())) ==
            strWanted)
        {
            return entry.path();
        }
    }
    return std::nullopt;
}

EFolderState GetFolderState(const std::filesystem::path& path, std::string& strError)
{
    std::error_code error;
    if (!std::filesystem::exists(path, error))
    {
        return EFolderState::MISSING;
    }
    if (!std::filesystem::is_directory(path, error))
    {
        return EFolderState::NOT_A_FOLDER;
    }
    const bool bEmpty = std::filesystem::is_empty(path, error);
    if (error)
    {
        strError = error.message();
        return EFolderState::UNREADABLE;
    }
    return bEmpty ? EFolderState::EMPTY : EFolderState::HAS_CONTENT;
}

bool CreateFolders(const std::filesystem::path& folder, std::string& strError)
{
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error)
    {
        strError = error.message();
        return false;
    }
    return true;
}

bool WriteWholeFile(const std::filesystem::path& path, std::span<const std::uint8_t> data, std::string& strError)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
    if (!file)
    {
        strError = "cannot be written";
        return false;
    }
    return true;
}

bool WriteTextFile(const std::filesystem::path& path, std::string_view strText, std::string& strError)
{
    return WriteWholeFile(path, {reinterpret_cast<const std::uint8_t*>(strText.data()), strText.size()}, strError);
}

} // namespace amber::toolkit
