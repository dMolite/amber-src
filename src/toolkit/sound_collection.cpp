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
#include <utility>

namespace amber::toolkit
{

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

} // namespace amber::toolkit
