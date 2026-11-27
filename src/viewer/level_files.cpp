/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_files.cpp
 * Purpose: Finding and reading the files beside a level file.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/level_files.hpp"

#include "core/log.hpp"

#include <SDL3/SDL.h>

namespace amber
{

std::string GetDirectory(const std::string& strPath)
{
    const std::size_t uSeparator = strPath.find_last_of("/\\");
    return uSeparator == std::string::npos ? "." : strPath.substr(0, uSeparator);
}

std::optional<std::vector<std::uint8_t>> ReadSibling(const std::string& strDirectory, const std::string& strName)
{
    int iCount = 0;
    char** pMatches = SDL_GlobDirectory(strDirectory.c_str(), strName.c_str(), SDL_GLOB_CASEINSENSITIVE, &iCount);
    if (pMatches == nullptr || iCount == 0)
    {
        SDL_free(static_cast<void*>(pMatches));
        LogWarning("No file '{}' in '{}'", strName, strDirectory);
        return std::nullopt;
    }
    const std::string strPath = strDirectory + "/" + pMatches[0];
    SDL_free(static_cast<void*>(pMatches));

    std::size_t uSize = 0;
    void* pFile = SDL_LoadFile(strPath.c_str(), &uSize);
    if (pFile == nullptr)
    {
        LogWarning("Cannot read '{}': {}", strPath, SDL_GetError());
        return std::nullopt;
    }
    const auto* pBytes = static_cast<const std::uint8_t*>(pFile);
    std::vector<std::uint8_t> vecData(pBytes, pBytes + uSize);
    SDL_free(pFile);
    return vecData;
}

} // namespace amber
