/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_files.hpp
 * Purpose: Finds and reads the files which lie beside a level file.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace amber
{

// The directory of a file path, "." for a path without one.
std::string GetDirectory(const std::string& strPath);

// Reads the file with this name in the directory (UTF-8), ignoring the case of
// the name, which differs between the files of a level. Returns nothing and logs
// the reason.
std::optional<std::vector<std::uint8_t>> ReadSibling(const std::string& strDirectory, const std::string& strName);

} // namespace amber
