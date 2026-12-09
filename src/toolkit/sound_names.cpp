/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_names.cpp
 * Purpose: Collects names of sounds and sound materials from value tables.
 * Source:  Our own analysis, see docs/formats/audio.md and valuetable.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/sound_names.hpp"

#include "formats/audio.hpp"
#include "formats/container.hpp"
#include "formats/text.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <system_error>
#include <variant>

namespace amber::toolkit
{

namespace
{

constexpr std::uint32_t NO_GROUP = std::numeric_limits<std::uint32_t>::max();
constexpr std::string_view SOUND_MATERIAL = "SoundMaterial";
constexpr std::string_view LEVEL_ENDING = ".grf";

// The group of every value, NO_GROUP for the property sets.
std::vector<std::uint32_t> FindGroups(const formats::SValueTable& table)
{
    std::vector<std::uint32_t> vecGroups(table.vecValues.size(), NO_GROUP);
    for (std::uint32_t uValue = 0; uValue < table.vecValues.size(); ++uValue)
    {
        if (const auto* pGroup = std::get_if<formats::ValueGroup>(&table.vecValues[uValue].content))
        {
            for (const std::uint32_t uMember : *pGroup)
            {
                vecGroups[uMember] = uValue;
            }
        }
    }
    return vecGroups;
}

std::string PropertyPath(const formats::SValueTable& table, const std::vector<std::uint32_t>& vecGroups,
                         std::uint32_t uValue)
{
    // From the property up to the property set; groups only hold values with
    // smaller numbers, so this ends.
    std::vector<std::uint32_t> vecChain{uValue};
    for (std::uint32_t uGroup = vecGroups[uValue]; uGroup != NO_GROUP; uGroup = vecGroups[uGroup])
    {
        vecChain.push_back(uGroup);
    }
    std::string strPath;
    for (auto it = vecChain.rbegin(); it != vecChain.rend(); ++it)
    {
        if (!strPath.empty())
        {
            strPath += '.';
        }
        strPath += table.vecStrings[table.vecValues[*it].uName].strText;
    }
    return strPath;
}

void SetName(std::string& strName, std::string_view strText)
{
    if (strName.empty())
    {
        strName = formats::ToLower(strText);
    }
}

// The uses of a level stand together at the end, so only those are compared.
void AddUse(SNamedId& named, std::string_view strLevel, std::string strProperty)
{
    for (auto it = named.vecUses.rbegin(); it != named.vecUses.rend() && it->strLevel == strLevel; ++it)
    {
        if (it->strProperty == strProperty)
        {
            return;
        }
    }
    named.vecUses.push_back({std::string(strLevel), std::move(strProperty)});
}

} // namespace

void AddSoundNames(const formats::SValueTable& table, std::string_view strLevel,
                   const std::unordered_set<std::uint32_t>& soundIds,
                   const std::unordered_set<std::uint32_t>& materialIds, SSoundNames& names)
{
    std::vector<std::uint32_t> vecGroups;
    for (std::uint32_t uValue = 0; uValue < table.vecValues.size(); ++uValue)
    {
        const formats::SValue& value = table.vecValues[uValue];
        const auto* pText = std::get_if<std::string>(&value.content);
        if (pText == nullptr)
        {
            continue;
        }
        const std::uint32_t uId = formats::SoundNameId(*pText);
        const bool bSound = soundIds.contains(uId);
        const bool bMaterial = materialIds.contains(uId);
        if (!bSound && !bMaterial)
        {
            continue;
        }
        if (vecGroups.empty())
        {
            vecGroups = FindGroups(table);
        }
        const bool bMaterialProperty =
            formats::EqualsIgnoringCase(table.vecStrings[value.uName].strText, SOUND_MATERIAL);
        if (bSound)
        {
            SNamedId& sound = names.sounds[uId];
            SetName(sound.strName, *pText);
            if (!bMaterialProperty)
            {
                AddUse(sound, strLevel, PropertyPath(table, vecGroups, uValue));
            }
        }
        if (bMaterial && bMaterialProperty)
        {
            SetName(names.materials[uId], *pText);
        }
    }
}

SSoundNames CollectSoundNames(const std::filesystem::path& folder, const std::unordered_set<std::uint32_t>& soundIds,
                              const std::unordered_set<std::uint32_t>& materialIds,
                              std::vector<std::string>& vecWarnings)
{
    std::vector<std::filesystem::path> vecLevels;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
    {
        const std::filesystem::path& path = it->path();
        if (formats::EqualsIgnoringCase(PathToUtf8(path.extension()), LEVEL_ENDING))
        {
            vecLevels.push_back(path);
        }
    }
    if (error)
    {
        vecWarnings.push_back(std::format("{}: {}", PathToUtf8(folder), error.message()));
    }
    std::sort(vecLevels.begin(), vecLevels.end(), [](const auto& a, const auto& b)
              { return formats::LessIgnoringCase(PathToUtf8(a.filename()), PathToUtf8(b.filename())); });

    SSoundNames names;
    for (const std::filesystem::path& path : vecLevels)
    {
        const std::string strFile = PathToUtf8(path.filename());
        std::string strError;
        const auto container = OpenLevel(path, strError);
        if (!container)
        {
            vecWarnings.push_back(std::format("{}: {}", strFile, strError));
            continue;
        }
        for (const formats::SContainerEntry& entry : container->GetEntries())
        {
            if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::VALUE_TABLE))
            {
                continue;
            }
            const auto table = formats::ParseValueTable(container->GetData(entry), strError);
            if (!table)
            {
                vecWarnings.push_back(std::format("{}: {}", strFile, strError));
                continue;
            }
            AddSoundNames(*table, PathToUtf8(path.stem()), soundIds, materialIds, names);
        }
    }
    return names;
}

} // namespace amber::toolkit
