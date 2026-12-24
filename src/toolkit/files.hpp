/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    files.hpp
 * Purpose: Reading and writing whole files, finding files whatever the case of
 *          their names, and checking an output folder before writing into it.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/progress.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace amber::toolkit
{

// A path from UTF-8 text, as SDL and the configuration deliver it.
std::filesystem::path PathFromUtf8(std::string_view strPath);

// The path as UTF-8 text, the opposite of PathFromUtf8.
std::string PathToUtf8(const std::filesystem::path& path);

// The name of the file at the end of a UTF-8 path, with its ending.
std::string FileNameOf(std::string_view strPath);

// True if both UTF-8 paths name the same file as far as their text tells; on
// Windows neither case nor the kind of the slashes matters.
bool IsSamePath(std::string_view strA, std::string_view strB);

// The folder of a file, "." for a path without one.
std::filesystem::path FolderOf(const std::filesystem::path& file);

// Returns nothing if the file cannot be opened or read completely, or if
// pProgress is canceled. pProgress, if given, gets a part "Reading <name>"
// counting the bytes.
std::optional<std::vector<std::uint8_t>> ReadWholeFile(const std::filesystem::path& path,
                                                       formats::CProgress* pProgress = nullptr);

// Reads single parts of a large file.
class CFileReader
{
public:
    // Returns false if the file cannot be opened.
    bool Open(const std::filesystem::path& path);

    std::uint64_t GetSize() const
    {
        return m_uSize;
    }

    // The uSize bytes from uOffset on; nothing if the file does not hold them
    // or cannot be read.
    std::optional<std::vector<std::uint8_t>> Read(std::uint64_t uOffset, std::size_t uSize);

private:
    std::ifstream m_file;
    std::uint64_t m_uSize = 0;
};

// Finds a file in the folder whatever its case, as the files of the game differ
// in it and other systems than Windows tell the cases apart.
std::optional<std::filesystem::path> FindFileIgnoringCase(const std::filesystem::path& folder,
                                                          std::string_view strFileName);

// The files in the folder, not below it, whose names end in strExtension
// (such as ".grf") whatever its case, sorted by name ignoring case. Empty if
// the folder cannot be read.
std::vector<std::filesystem::path> FindFilesWithExtension(const std::filesystem::path& folder,
                                                          std::string_view strExtension);

enum class EFolderState
{
    MISSING,
    EMPTY,
    HAS_CONTENT,
    NOT_A_FOLDER,
    UNREADABLE,
};

// What lies at the path. strError holds the reason for UNREADABLE.
EFolderState GetFolderState(const std::filesystem::path& path, std::string& strError);

// Creates the folder and its parents. Returns false and a reason in strError.
bool CreateFolders(const std::filesystem::path& folder, std::string& strError);

// Returns false and a reason in strError if the file cannot be written
// completely.
bool WriteWholeFile(const std::filesystem::path& path, std::span<const std::uint8_t> data, std::string& strError);
bool WriteTextFile(const std::filesystem::path& path, std::string_view strText, std::string& strError);

} // namespace amber::toolkit
