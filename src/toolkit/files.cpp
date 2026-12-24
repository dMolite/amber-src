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

#include <algorithm>
#include <fstream>
#include <system_error>

namespace amber::toolkit
{

namespace
{

// Bytes read at once, between two reports of the progress.
constexpr std::size_t READ_CHUNK = std::size_t{1024} * 1024;

} // namespace

std::filesystem::path PathFromUtf8(std::string_view strPath)
{
    return {std::u8string(strPath.begin(), strPath.end())};
}

std::string PathToUtf8(const std::filesystem::path& path)
{
    const std::u8string strUtf8 = path.u8string();
    return {strUtf8.begin(), strUtf8.end()};
}

std::string FileNameOf(std::string_view strPath)
{
    return PathToUtf8(PathFromUtf8(strPath).filename());
}

bool IsSamePath(std::string_view strA, std::string_view strB)
{
    const std::filesystem::path pathA = PathFromUtf8(strA).lexically_normal();
    const std::filesystem::path pathB = PathFromUtf8(strB).lexically_normal();
#ifdef _WIN32
    return formats::EqualsIgnoringCase(PathToUtf8(pathA), PathToUtf8(pathB));
#else
    return pathA == pathB;
#endif
}

std::filesystem::path FolderOf(const std::filesystem::path& file)
{
    std::filesystem::path folder = file.parent_path();
    return folder.empty() ? std::filesystem::path(".") : folder;
}

std::optional<std::vector<std::uint8_t>> ReadWholeFile(const std::filesystem::path& path, formats::CProgress* pProgress)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
    {
        return std::nullopt;
    }
    const std::streamoff size = file.tellg();
    if (size < 0)
    {
        return std::nullopt;
    }
    file.seekg(0);
    const auto uSize = static_cast<std::size_t>(size);
    formats::BeginPart(pProgress, "Reading " + PathToUtf8(path.filename()), uSize, formats::EProgressUnit::BYTES);
    std::vector<std::uint8_t> vecData(uSize);
    std::size_t uRead = 0;
    while (uRead < uSize)
    {
        const std::size_t uChunk = std::min(READ_CHUNK, uSize - uRead);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): istream reads into char.
        file.read(reinterpret_cast<char*>(vecData.data() + uRead), static_cast<std::streamsize>(uChunk));
        if (!file)
        {
            return std::nullopt;
        }
        uRead += uChunk;
        formats::SetDone(pProgress, uRead);
        if (formats::IsCanceled(pProgress))
        {
            return std::nullopt;
        }
    }
    return vecData;
}

bool CFileReader::Open(const std::filesystem::path& path)
{
    m_uSize = 0;
    m_file = std::ifstream(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = m_file ? std::streamoff{m_file.tellg()} : -1;
    if (size < 0)
    {
        return false;
    }
    m_uSize = static_cast<std::uint64_t>(size);
    return true;
}

std::optional<std::vector<std::uint8_t>> CFileReader::Read(std::uint64_t uOffset, std::size_t uSize)
{
    if (uOffset > m_uSize || uSize > m_uSize - uOffset)
    {
        return std::nullopt;
    }
    std::vector<std::uint8_t> vecData(uSize);
    m_file.clear();
    m_file.seekg(static_cast<std::streamoff>(uOffset));
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): istream reads into char.
    m_file.read(reinterpret_cast<char*>(vecData.data()), static_cast<std::streamsize>(uSize));
    if (!m_file)
    {
        return std::nullopt;
    }
    return vecData;
}

std::optional<std::filesystem::path> FindFileIgnoringCase(const std::filesystem::path& folder,
                                                          std::string_view strFileName)
{
    const std::filesystem::path searched = folder.empty() ? std::filesystem::path(".") : folder;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(searched, error))
    {
        if (formats::EqualsIgnoringCase(PathToUtf8(entry.path().filename()), strFileName))
        {
            return entry.path();
        }
    }
    return std::nullopt;
}

std::vector<std::filesystem::path> FindFilesWithExtension(const std::filesystem::path& folder,
                                                          std::string_view strExtension)
{
    std::vector<std::filesystem::path> vecFound;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator(folder, error))
    {
        const std::string strName = PathToUtf8(entry.path().filename());
        if (entry.is_regular_file(error) && strName.size() > strExtension.size() &&
            formats::EqualsIgnoringCase(std::string_view(strName).substr(strName.size() - strExtension.size()),
                                        strExtension))
        {
            vecFound.push_back(entry.path());
        }
    }
    std::ranges::sort(vecFound, [](const std::filesystem::path& a, const std::filesystem::path& b)
                      { return formats::LessIgnoringCase(PathToUtf8(a.filename()), PathToUtf8(b.filename())); });
    return vecFound;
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
