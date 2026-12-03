/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    read_file.hpp
 * Purpose: Reads a whole file into memory, shared by the developer tools.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>

namespace amber::tools
{

// Returns nothing if the file cannot be opened or read completely.
inline std::optional<std::vector<std::uint8_t>> ReadFile(const char* szPath)
{
    std::ifstream file(std::filesystem::path(szPath), std::ios::binary);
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

} // namespace amber::tools
