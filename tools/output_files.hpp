/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    output_files.hpp
 * Purpose: Writing files into an output directory without overwriting by
 *          accident, shared by the developer tools.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <system_error>

namespace amber::tools
{

// True if the path can receive the files: it does not exist, is an empty
// directory, or (only with bForce) a directory with content. Says why not in
// strReason.
inline bool IsUsableTarget(const std::filesystem::path& path, bool bForce, std::string& strReason)
{
    std::error_code error;
    if (!std::filesystem::exists(path, error))
    {
        return true;
    }
    if (!std::filesystem::is_directory(path, error))
    {
        strReason = "exists and is not a directory";
        return false;
    }
    const bool bEmpty = std::filesystem::is_empty(path, error);
    if (error)
    {
        strReason = "cannot be read: " + error.message();
        return false;
    }
    if (!bEmpty && !bForce)
    {
        strReason = "is not empty (--force writes into it anyway)";
        return false;
    }
    return true;
}

// Creates the directory and its parents. Reports the reason on stderr if that
// fails.
inline bool CreateDirectories(const std::filesystem::path& directory)
{
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error)
    {
        std::fprintf(stderr, "Cannot create '%s': %s\n", directory.string().c_str(), error.message().c_str());
        return false;
    }
    return true;
}

// Reports the file on stderr if it cannot be written completely.
inline bool WriteFile(const std::filesystem::path& path, std::span<const std::uint8_t> data)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
    if (!file)
    {
        std::fprintf(stderr, "Cannot write '%s', the directory may be incomplete\n", path.string().c_str());
        return false;
    }
    return true;
}

inline bool WriteText(const std::filesystem::path& path, const std::string& strText)
{
    return WriteFile(path, {reinterpret_cast<const std::uint8_t*>(strText.data()), strText.size()});
}

// Makes a name usable as a file name on Windows and Linux. Characters that are
// not allowed become '_', a leading dot is dropped (no hidden files), trailing
// dots and spaces are dropped, and names of Windows devices are changed.
inline std::string MakeSafeName(const std::string& strName)
{
    std::string strSafe;
    for (const char c : strName)
    {
        const bool bBad = static_cast<unsigned char>(c) < 0x20 || std::strchr("<>:\"/\\|?*", c) != nullptr;
        strSafe += bBad ? '_' : c;
    }
    const std::size_t uFirst = strSafe.find_first_not_of('.');
    const std::size_t uLast = strSafe.find_last_not_of(". ");
    strSafe = uFirst == std::string::npos || uLast == std::string::npos || uFirst > uLast
                  ? std::string()
                  : strSafe.substr(uFirst, uLast - uFirst + 1);
    constexpr std::size_t MAX_LENGTH = 100;
    if (strSafe.size() > MAX_LENGTH)
    {
        strSafe.resize(MAX_LENGTH);
    }

    std::string strStem = strSafe.substr(0, strSafe.find('.'));
    for (char& c : strStem)
    {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    const bool bDevice = strStem == "CON" || strStem == "PRN" || strStem == "AUX" || strStem == "NUL" ||
                         ((strStem.starts_with("COM") || strStem.starts_with("LPT")) && strStem.size() == 4 &&
                          strStem[3] >= '1' && strStem[3] <= '9');
    return bDevice ? "_" + strSafe : strSafe;
}

// "Map\as\X.bmp" becomes "X": the part after the last separator, without the
// extension, usable as a file name.
inline std::string TextureFileBase(const std::string& strName)
{
    const std::size_t uSeparator = strName.find_last_of("/\\");
    std::string strFile = uSeparator == std::string::npos ? strName : strName.substr(uSeparator + 1);
    const std::size_t uDot = strFile.find_last_of('.');
    if (uDot != std::string::npos && uDot > 0)
    {
        strFile.resize(uDot);
    }
    return MakeSafeName(strFile);
}

} // namespace amber::tools
