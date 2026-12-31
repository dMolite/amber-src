/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    hint_text.cpp
 * Purpose: The texts of the hints, see hint_text.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/hint_text.hpp"

#include "formats/program_text.hpp"
#include "formats/text.hpp"
#include "toolkit/files.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace amber::toolkit
{

namespace
{

// The number of a text is that of its hint and this.
constexpr std::int32_t FIRST_HINT_TEXT = 18000;
// The hints go up to 901; the texts from 19000 on would be something else.
constexpr std::int32_t MAX_HINT = 999;

constexpr std::string_view PROGRAM = "trespass.exe";
// The names of the versions we know begin like this.
constexpr std::array<std::string_view, 3> PROGRAM_STARTS{"trespass", "tpass", "tresce"};

} // namespace

std::vector<std::filesystem::path> FindGamePrograms(const std::filesystem::path& level,
                                                    const std::filesystem::path& game,
                                                    const std::filesystem::path& program)
{
    if (!program.empty())
    {
        return {program};
    }
    std::vector<std::filesystem::path> vecFolders;
    const auto addFolder = [&vecFolders](const std::filesystem::path& folder)
    {
        for (const std::filesystem::path& path : {folder.lexically_normal(), (folder / "..").lexically_normal()})
        {
            if (std::ranges::find(vecFolders, path) == vecFolders.end())
            {
                vecFolders.push_back(path);
            }
        }
    };
    addFolder(FolderOf(level));
    if (!game.empty())
    {
        addFolder(game / "");
    }
    std::vector<std::filesystem::path> vecPrograms;
    for (const std::filesystem::path& folder : vecFolders)
    {
        std::vector<std::filesystem::path> vecFound = FindFilesWithExtension(folder, ".exe");
        std::erase_if(vecFound,
                      [](const std::filesystem::path& path)
                      {
                          const std::string strName = formats::ToLower(PathToUtf8(path.filename()));
                          return std::ranges::none_of(PROGRAM_STARTS, [&strName](std::string_view strStart)
                                                      { return strName.starts_with(strStart); });
                      });
        std::ranges::stable_partition(vecFound, [](const std::filesystem::path& path)
                                      { return formats::EqualsIgnoringCase(PathToUtf8(path.filename()), PROGRAM); });
        vecPrograms.insert(vecPrograms.end(), vecFound.begin(), vecFound.end());
    }
    return vecPrograms;
}

std::optional<std::string> ReadHintText(const std::vector<std::filesystem::path>& vecPrograms, std::int32_t iHint)
{
    if (iHint < 0 || iHint > MAX_HINT)
    {
        return std::nullopt;
    }
    for (const std::filesystem::path& path : vecPrograms)
    {
        const auto data = ReadWholeFile(path);
        if (!data)
        {
            continue;
        }
        if (auto text = formats::ReadProgramText(*data, static_cast<std::uint32_t>(FIRST_HINT_TEXT + iHint)))
        {
            return text;
        }
    }
    return std::nullopt;
}

} // namespace amber::toolkit
