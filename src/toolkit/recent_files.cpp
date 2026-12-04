/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    recent_files.cpp
 * Purpose: The list of the files opened last, see recent_files.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/recent_files.hpp"

#include "formats/text.hpp"

#include <algorithm>

namespace amber::toolkit
{

namespace
{

bool IsSamePath(const std::string& strA, const std::string& strB)
{
#ifdef _WIN32
    return formats::EqualsIgnoringCase(strA, strB);
#else
    return strA == strB;
#endif
}

} // namespace

void CRecentFiles::Add(const std::string& strPath)
{
    if (strPath.empty())
    {
        return;
    }
    Remove(strPath);
    m_vecFiles.insert(m_vecFiles.begin(), strPath);
    if (m_vecFiles.size() > MAX_FILES)
    {
        m_vecFiles.resize(MAX_FILES);
    }
}

void CRecentFiles::Append(const std::string& strPath)
{
    if (strPath.empty() || m_vecFiles.size() >= MAX_FILES ||
        std::any_of(m_vecFiles.begin(), m_vecFiles.end(),
                    [&strPath](const std::string& strFile) { return IsSamePath(strFile, strPath); }))
    {
        return;
    }
    m_vecFiles.push_back(strPath);
}

void CRecentFiles::Remove(const std::string& strPath)
{
    std::erase_if(m_vecFiles, [&strPath](const std::string& strFile) { return IsSamePath(strFile, strPath); });
}

} // namespace amber::toolkit
