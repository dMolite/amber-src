/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    recent_files.hpp
 * Purpose: The list of the files opened last, newest first, as a menu shows it.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace amber::toolkit
{

class CRecentFiles
{
public:
    static constexpr std::size_t MAX_FILES = 8;

    // Puts the file at the front. A file already in the list moves there; the
    // oldest falls out beyond MAX_FILES. On Windows paths are compared without
    // case. Empty paths are ignored.
    void Add(const std::string& strPath);

    // Adds at the end, for reading a stored list that is already in order.
    void Append(const std::string& strPath);

    void Remove(const std::string& strPath);

    void Clear()
    {
        m_vecFiles.clear();
    }

    const std::vector<std::string>& Get() const
    {
        return m_vecFiles;
    }

private:
    std::vector<std::string> m_vecFiles;
};

} // namespace amber::toolkit
