/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_check.cpp
 * Purpose: Developer tool that reads a .scn file together with its .grf file and
 *          checks that the scene parser understands every block it can name. It
 *          only reads and prints, it never writes game data to disk.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/scene.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/scene_blocks.hpp"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <map>
#include <string>
#include <utility>

namespace amber
{

using formats::SContainerEntry;

static int Check(const std::filesystem::path& scnPath)
{
    std::string strError;
    const auto container = toolkit::OpenLevel(scnPath, strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", scnPath.string().c_str(), strError.c_str());
        return 1;
    }
    const auto scene = formats::ParseScene(*container, strError);
    if (!scene)
    {
        std::fprintf(stderr, "%s: %s\n", scnPath.string().c_str(), strError.c_str());
        return 1;
    }
    std::printf("%s: version %u, level '%s'\n", scnPath.string().c_str(), scene->header.uVersion,
                scene->header.strLevelPath.c_str());
    std::printf("  trees: %zu + %zu + %zu nodes, %zu partitions, %zu blocks, %zu animals, camera %s, terrain %s\n",
                scene->vecHierarchy.size(), scene->vecTriggerHierarchy.size(), scene->vecTerrainHierarchy.size(),
                scene->vecPartitions.size(), scene->vecBlocks.size(), scene->vecAnimalNames.size(),
                scene->camera ? "yes" : "no", scene->terrain ? "yes" : "no");

    const auto levelPath = toolkit::FindSceneLevel(scnPath, scene->header.strLevelPath, strError);
    if (!levelPath)
    {
        std::printf("  level file: %s\n", strError.c_str());
        return 0;
    }
    const auto grf = toolkit::OpenLevel(*levelPath, strError);
    if (!grf)
    {
        std::printf("  level file %s: %s\n", levelPath->filename().string().c_str(), strError.c_str());
        return 1;
    }
    const auto placements = toolkit::ReadScenePlacements(*grf, strError);
    if (!placements)
    {
        std::printf("  level file: %s\n", strError.c_str());
        return 1;
    }

    std::string strGroupError;
    const auto groups = formats::FindGroups(*scene, toolkit::SceneLeafIds(*scene, *placements), strGroupError);
    std::printf("  groups: %s\n", groups ? std::to_string(groups->size()).c_str() : strGroupError.c_str());

    std::map<std::string, std::pair<std::size_t, std::size_t>> counts; // kind -> read, failed
    std::map<std::string, std::string> firstError;
    std::map<toolkit::ESceneName, std::size_t> names;
    for (const toolkit::SSceneBlockInfo& info : toolkit::NameSceneBlocks(*container, *scene, &*placements))
    {
        ++names[info.nameSource];
        std::string strKind(toolkit::SceneBlockKindName(info.kind));
        if (!info.strClass.empty() && info.kind != toolkit::ESceneBlockKind::TRANSFORM)
        {
            strKind += " " + info.strClass;
        }
        std::string strBlockError;
        const SContainerEntry* pEntry = container->FindById(info.block.uEntryId);
        const bool bOk =
            toolkit::ParseSceneBlock(container->GetData(*pEntry), scene->header.uVersion, info, strBlockError)
                .has_value();
        auto& count = counts[strKind];
        ++(bOk ? count.first : count.second);
        if (!bOk && !firstError.contains(strKind))
        {
            firstError[strKind] = strBlockError;
        }
    }
    std::printf("  names: %zu placements, %zu parts, %zu of the level, %zu unknown\n",
                names[toolkit::ESceneName::PLACEMENT], names[toolkit::ESceneName::PART],
                names[toolkit::ESceneName::LEVEL], names[toolkit::ESceneName::UNKNOWN]);
    for (const auto& [strKind, count] : counts)
    {
        const char* szSeparator = count.second != 0 ? ": " : "";
        const char* szError = count.second != 0 ? firstError[strKind].c_str() : "";
        std::printf("  %-52s %6zu read, %zu failed%s%s\n", strKind.c_str(), count.first, count.second, szSeparator,
                    szError);
    }
    return 0;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    if (iArgumentCount < 2)
    {
        std::fprintf(stderr, "Usage: amber_scene_check <file.scn>...\n");
        return 2;
    }
    int iResult = 0;
    for (int i = 1; i < iArgumentCount; ++i)
    {
        try
        {
            iResult |= amber::Check(pArguments[i]);
        }
        catch (const std::exception& error)
        {
            std::fprintf(stderr, "%s: %s\n", pArguments[i], error.what());
            iResult = 1;
        }
    }
    return iResult;
}
