/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_cache.cpp
 * Purpose: Reading and writing the sound cache, see sound_cache.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/sound_cache.hpp"

#include "toolkit/files.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <string_view>
#include <system_error>
#include <utility>

namespace amber::toolkit
{

namespace
{

// The first line, with the version of the layout below it.
constexpr std::string_view CACHE_HEAD = "Amber Explorer sound cache 1";

// Lines: "L size time name path" starts a level, then "S id name" for a sound,
// "U id property" for a use of it and "M id name" for a sound material, the
// fields separated by tabs.
std::vector<std::string_view> SplitFields(std::string_view strLine)
{
    std::vector<std::string_view> vecFields;
    std::size_t uStart = 0;
    while (true)
    {
        const std::size_t uTab = strLine.find('\t', uStart);
        vecFields.push_back(strLine.substr(uStart, uTab - uStart));
        if (uTab == std::string_view::npos)
        {
            return vecFields;
        }
        uStart = uTab + 1;
    }
}

template <typename T> bool ParseNumber(std::string_view strText, T& value, int iBase = 10)
{
    if (strText.empty())
    {
        return false;
    }
    // from_chars takes the end, so the text needs no terminating zero.
    const char* pBegin = &strText.front();
    const char* pEnd = pBegin + strText.size();
    const auto [pStop, error] = std::from_chars(pBegin, pEnd, value, iBase);
    return error == std::errc() && pStop == pEnd;
}

template <typename T> std::vector<std::uint32_t> SortedIds(const T& map)
{
    std::vector<std::uint32_t> vecIds;
    vecIds.reserve(map.size());
    for (const auto& entry : map)
    {
        vecIds.push_back(entry.first);
    }
    std::sort(vecIds.begin(), vecIds.end());
    return vecIds;
}

bool SameFile(const SCachedLevel& a, const SCachedLevel& b)
{
    return a.uSize == b.uSize && a.iModified == b.iModified;
}

} // namespace

std::optional<SCachedLevel> StampLevel(const std::filesystem::path& path)
{
    std::error_code error;
    const std::uintmax_t uSize = std::filesystem::file_size(path, error);
    if (error)
    {
        return std::nullopt;
    }
    const auto modified = std::filesystem::last_write_time(path, error);
    if (error)
    {
        return std::nullopt;
    }
    SCachedLevel level;
    level.strPath = PathToUtf8(path);
    level.strName = PathToUtf8(path.stem());
    level.uSize = uSize;
    level.iModified = static_cast<std::int64_t>(modified.time_since_epoch().count());
    return level;
}

std::optional<SSoundCache> ReadSoundCache(const std::filesystem::path& path, std::string& strError)
{
    std::error_code error;
    if (!std::filesystem::exists(path, error))
    {
        return SSoundCache{};
    }
    const auto data = ReadWholeFile(path);
    if (!data)
    {
        strError = "the sound cache cannot be read";
        return std::nullopt;
    }
    const std::string_view strText(reinterpret_cast<const char*>(data->data()), data->size());
    SSoundCache cache;
    std::size_t uLineNumber = 0;
    std::size_t uStart = 0;
    while (uStart < strText.size())
    {
        std::size_t uEnd = strText.find('\n', uStart);
        uEnd = uEnd == std::string_view::npos ? strText.size() : uEnd;
        std::string_view strLine = strText.substr(uStart, uEnd - uStart);
        uStart = uEnd + 1;
        ++uLineNumber;
        if (!strLine.empty() && strLine.back() == '\r')
        {
            strLine.remove_suffix(1);
        }
        const auto Fail = [&strError, uLineNumber](std::string_view strReason)
        {
            strError = std::format("line {} of the sound cache: {}", uLineNumber, strReason);
            return std::nullopt;
        };
        if (uLineNumber == 1)
        {
            if (strLine != CACHE_HEAD)
            {
                return Fail("not a sound cache of this version");
            }
            continue;
        }
        if (strLine.empty())
        {
            continue;
        }
        const std::vector<std::string_view> vecFields = SplitFields(strLine);
        if (vecFields[0] == "L")
        {
            SCachedLevel level;
            if (vecFields.size() != 5 || !ParseNumber(vecFields[1], level.uSize) ||
                !ParseNumber(vecFields[2], level.iModified))
            {
                return Fail("damaged level");
            }
            level.strName = vecFields[3];
            level.strPath = vecFields[4];
            cache.vecLevels.push_back(std::move(level));
            continue;
        }
        std::uint32_t uId = 0;
        if (vecFields.size() != 3 || !ParseNumber(vecFields[1], uId, 16))
        {
            return Fail("damaged line");
        }
        if (cache.vecLevels.empty())
        {
            return Fail("names before the first level");
        }
        SCachedLevel& level = cache.vecLevels.back();
        const std::string strValue(vecFields[2]);
        if (vecFields[0] == "S")
        {
            level.names.sounds[uId].strName = strValue;
        }
        else if (vecFields[0] == "U")
        {
            level.names.sounds[uId].vecUses.push_back({level.strName, strValue});
        }
        else if (vecFields[0] == "M")
        {
            level.names.materials[uId] = strValue;
        }
        else
        {
            return Fail("unknown kind of line");
        }
    }
    if (uLineNumber == 0)
    {
        strError = "the sound cache is empty";
        return std::nullopt;
    }
    return cache;
}

bool WriteSoundCache(const std::filesystem::path& path, const SSoundCache& cache, std::string& strError)
{
    std::string strText(CACHE_HEAD);
    strText += '\n';
    for (const SCachedLevel& level : cache.vecLevels)
    {
        strText += std::format("L\t{}\t{}\t{}\t{}\n", level.uSize, level.iModified, level.strName, level.strPath);
        for (const std::uint32_t uId : SortedIds(level.names.sounds))
        {
            const SNamedId& named = level.names.sounds.at(uId);
            strText += std::format("S\t{:08X}\t{}\n", uId, named.strName);
            for (const SNameUse& use : named.vecUses)
            {
                strText += std::format("U\t{:08X}\t{}\n", uId, use.strProperty);
            }
        }
        for (const std::uint32_t uId : SortedIds(level.names.materials))
        {
            strText += std::format("M\t{:08X}\t{}\n", uId, level.names.materials.at(uId));
        }
    }
    return WriteTextFile(path, strText, strError);
}

void AddToSoundCache(SSoundCache& cache, SCachedLevel level)
{
    const auto found = std::find_if(cache.vecLevels.begin(), cache.vecLevels.end(),
                                    [&level](const SCachedLevel& known) { return known.strPath == level.strPath; });
    if (found == cache.vecLevels.end())
    {
        cache.vecLevels.push_back(std::move(level));
    }
    else if (!SameFile(*found, level))
    {
        *found = std::move(level);
    }
    else
    {
        MergeSoundNames(found->names, level.names);
    }
}

std::size_t DropChangedLevels(SSoundCache& cache)
{
    const auto uBefore = cache.vecLevels.size();
    std::erase_if(cache.vecLevels,
                  [](const SCachedLevel& level)
                  {
                      const std::optional<SCachedLevel> now = StampLevel(PathFromUtf8(level.strPath));
                      return !now || !SameFile(*now, level);
                  });
    return uBefore - cache.vecLevels.size();
}

SSoundNames MergeSoundCache(const SSoundCache& cache)
{
    SSoundNames names;
    for (const SCachedLevel& level : cache.vecLevels)
    {
        MergeSoundNames(names, level.names);
    }
    return names;
}

} // namespace amber::toolkit
