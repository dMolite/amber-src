/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_collection.cpp
 * Purpose: Several audio archives together, see sound_collection.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/sound_collection.hpp"

#include "toolkit/files.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace amber::toolkit
{

namespace
{

bool ContainsPath(std::span<const std::filesystem::path> paths, const std::filesystem::path& path)
{
    const std::string strPath = PathToUtf8(path);
    return std::any_of(paths.begin(), paths.end(), [&strPath](const std::filesystem::path& other)
                       { return IsSamePath(PathToUtf8(other), strPath); });
}

} // namespace

std::size_t CSoundCollection::Add(SAudioFile archive)
{
    std::size_t uPosition = m_vecArchives.size();
    if (const auto known = FindArchive(archive.path))
    {
        uPosition = *known;
        m_vecArchives[uPosition] = std::move(archive);
    }
    else
    {
        m_vecArchives.push_back(std::move(archive));
    }
    BuildIndex();
    return uPosition;
}

bool CSoundCollection::Remove(const std::filesystem::path& path)
{
    const auto uPosition = FindArchive(path);
    if (!uPosition)
    {
        return false;
    }
    m_vecArchives.erase(m_vecArchives.begin() + static_cast<std::ptrdiff_t>(*uPosition));
    BuildIndex();
    return true;
}

void CSoundCollection::Clear()
{
    m_vecArchives.clear();
    m_places.clear();
}

std::optional<std::size_t> CSoundCollection::FindArchive(const std::filesystem::path& path) const
{
    const std::string strPath = PathToUtf8(path);
    const auto found = std::find_if(m_vecArchives.begin(), m_vecArchives.end(), [&strPath](const SAudioFile& archive)
                                    { return IsSamePath(PathToUtf8(archive.path), strPath); });
    if (found == m_vecArchives.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - m_vecArchives.begin());
}

std::size_t CSoundCollection::GetSoundCount() const
{
    std::size_t uCount = 0;
    for (const SAudioFile& archive : m_vecArchives)
    {
        uCount += archive.archive.vecEntries.size();
    }
    return uCount;
}

bool CSoundCollection::Contains(const SSoundPlace& place) const
{
    return place.uArchive < m_vecArchives.size() &&
           place.uIndex < m_vecArchives[place.uArchive].archive.vecEntries.size();
}

const SAudioFile& CSoundCollection::GetArchive(const SSoundPlace& place) const
{
    return m_vecArchives[place.uArchive];
}

std::uint32_t CSoundCollection::GetId(const SSoundPlace& place) const
{
    return GetArchive(place).archive.vecEntries[place.uIndex].uSoundId;
}

const std::optional<formats::SSoundBlock>& CSoundCollection::GetSound(const SSoundPlace& place) const
{
    return GetArchive(place).vecSounds[place.uIndex];
}

std::span<const SSoundPlace> CSoundCollection::Find(std::uint32_t uSoundId) const
{
    const auto found = m_places.find(uSoundId);
    if (found == m_places.end())
    {
        return {};
    }
    return found->second;
}

void CSoundCollection::BuildIndex()
{
    m_places.clear();
    for (std::size_t uArchive = 0; uArchive < m_vecArchives.size(); ++uArchive)
    {
        const std::vector<formats::SAudioEntry>& vecEntries = m_vecArchives[uArchive].archive.vecEntries;
        for (std::size_t uIndex = 0; uIndex < vecEntries.size(); ++uIndex)
        {
            m_places[vecEntries[uIndex].uSoundId].push_back({uArchive, uIndex});
        }
    }
}

std::vector<std::filesystem::path> FindLevelArchives(const std::filesystem::path& level,
                                                     std::span<const std::string> list)
{
    if (list.empty())
    {
        return FindFilesWithExtension(FolderOf(level), ".tpa");
    }
    std::vector<std::filesystem::path> vecPaths;
    vecPaths.reserve(list.size());
    for (const std::string& strPath : list)
    {
        vecPaths.push_back(PathFromUtf8(strPath).lexically_normal());
    }
    return vecPaths;
}

SAudioFilesRead ReadAudioFiles(std::span<const std::filesystem::path> paths, formats::CProgress& progress)
{
    SAudioFilesRead read;
    for (const std::filesystem::path& path : paths)
    {
        progress.BeginStep("Reading a sound archive");
        std::string strError;
        auto archive = ReadAudioFile(path, strError, &progress);
        if (progress.IsCanceled())
        {
            break;
        }
        if (archive)
        {
            read.vecArchives.push_back(std::move(*archive));
        }
        else
        {
            read.vecErrors.push_back(std::format("'{}': {}", PathToUtf8(path), strError));
        }
    }
    return read;
}

SArchiveChange ChangeArchives(const CSoundCollection& sounds, std::span<const std::filesystem::path> loaded,
                              std::span<const std::filesystem::path> wanted)
{
    SArchiveChange change;
    for (const std::filesystem::path& path : loaded)
    {
        if (sounds.FindArchive(path) && !ContainsPath(wanted, path))
        {
            change.vecClose.push_back(path);
        }
    }
    for (const std::filesystem::path& path : wanted)
    {
        if (!sounds.FindArchive(path) && !ContainsPath(change.vecLoad, path))
        {
            change.vecLoad.push_back(path);
        }
    }
    return change;
}

} // namespace amber::toolkit
