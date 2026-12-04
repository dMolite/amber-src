/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    cli.hpp
 * Purpose: What the command line tools share: reading the arguments, the
 *          messages about the output folder and the guard around main.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "toolkit/files.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace amber::tools
{

struct SArguments
{
    // The one argument without a leading '-'.
    const char* szInput = nullptr;
    // Value of --write, nullptr without it.
    const char* szWriteTo = nullptr;
    bool bForce = false;
    // Further options with a value, in the order given.
    std::vector<std::pair<std::string_view, const char*>> vecOptions;

    // Value of an option, or nullptr if it was not given.
    const char* Get(std::string_view strOption) const
    {
        for (const auto& [strName, szValue] : vecOptions)
        {
            if (strName == strOption)
            {
                return szValue;
            }
        }
        return nullptr;
    }
};

// Reads "<input> [--write <folder>] [--force]" and the options in
// valueOptions, each with one value and at most once. Returns false for
// anything else, and if the input is missing.
inline bool ParseArguments(std::span<char*> arguments, std::initializer_list<std::string_view> valueOptions,
                           SArguments& result)
{
    for (std::size_t i = 1; i < arguments.size(); ++i)
    {
        const std::string_view strArgument = arguments[i];
        const bool bHasValue = i + 1 < arguments.size();
        if (strArgument == "--force")
        {
            result.bForce = true;
            continue;
        }
        if (strArgument == "--write" && bHasValue && result.szWriteTo == nullptr)
        {
            result.szWriteTo = arguments[++i];
            continue;
        }
        bool bKnown = false;
        for (const std::string_view strOption : valueOptions)
        {
            if (strArgument == strOption && bHasValue && result.Get(strOption) == nullptr)
            {
                result.vecOptions.emplace_back(strOption, arguments[++i]);
                bKnown = true;
                break;
            }
        }
        if (bKnown)
        {
            continue;
        }
        if (result.szInput != nullptr || strArgument.empty() || strArgument.front() == '-')
        {
            return false;
        }
        result.szInput = arguments[i];
    }
    return result.szInput != nullptr;
}

// Checks the folder of --write before anything is read or written. Prints why
// it cannot be used.
inline bool CheckOutputFolder(const char* szFolder, bool bForce)
{
    std::string strError;
    switch (toolkit::GetFolderState(std::filesystem::path(szFolder), strError))
    {
        case toolkit::EFolderState::MISSING:
        case toolkit::EFolderState::EMPTY:
            return true;
        case toolkit::EFolderState::HAS_CONTENT:
            if (bForce)
            {
                return true;
            }
            std::fprintf(stderr, "'%s' is not empty (--force writes into it anyway), nothing written.\n", szFolder);
            return false;
        case toolkit::EFolderState::NOT_A_FOLDER:
            std::fprintf(stderr, "'%s' exists and is not a directory, nothing written.\n", szFolder);
            return false;
        case toolkit::EFolderState::UNREADABLE:
            std::fprintf(stderr, "'%s' cannot be read: %s, nothing written.\n", szFolder, strError.c_str());
            return false;
    }
    return false;
}

inline bool CreateFolder(const std::filesystem::path& folder)
{
    std::string strError;
    if (!toolkit::CreateFolders(folder, strError))
    {
        std::fprintf(stderr, "Cannot create '%s': %s\n", folder.string().c_str(), strError.c_str());
        return false;
    }
    return true;
}

// The first failure ends a run, so that a full disk gives one message and not
// thousands.
inline bool WriteFile(const std::filesystem::path& path, std::span<const std::uint8_t> data)
{
    std::string strError;
    if (!toolkit::WriteWholeFile(path, data, strError))
    {
        std::fprintf(stderr, "Cannot write '%s', the directory may be incomplete\n", path.string().c_str());
        return false;
    }
    return true;
}

inline bool WriteText(const std::filesystem::path& path, std::string_view strText)
{
    return WriteFile(path, {reinterpret_cast<const std::uint8_t*>(strText.data()), strText.size()});
}

// Runs the tool and turns an exception into a message and exit code 1.
template <typename Function> int RunGuarded(Function&& run)
{
    try
    {
        return run();
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}

} // namespace amber::tools
