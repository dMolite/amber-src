/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    paths.hpp
 * Purpose: Folders the programs keep their own files in.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <string>

namespace amber
{

// Folder of the executable, with trailing separator. Config and log live there,
// so it has to be writable. Empty, which means the working directory, if the
// platform cannot report it.
std::string GetBaseDirectory();

} // namespace amber
