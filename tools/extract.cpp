/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    extract.cpp
 * Purpose: Command line tool that unpacks a .scn or .grf file. Without --write
 *          it only lists the blocks. With --write it writes the unpacked
 *          container, the name table and every block, named after its object,
 *          into a directory.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "cli.hpp"
#include "formats/container.hpp"
#include "toolkit/file_names.hpp"
#include "toolkit/level.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace amber
{

static void PrintUsage()
{
    std::fprintf(stderr, "Usage: amber_extract <file.scn|file.grf> [--write <directory> [--force]]\n"
                         "\n"
                         "  Without --write the blocks are only listed, nothing is written.\n"
                         "  With --write the directory is created and receives:\n"
                         "    container.bin           the unpacked container (a .grf is unpacked from SZDD)\n"
                         "    names.txt               key, use count and name of every name record\n"
                         "    blocks.txt              index, type, key, size and file of every block\n"
                         "    blocks/                 one file per block, named after its object, for example\n"
                         "                            rex_head.object.bin, rex_head.geometry.bin; a name\n"
                         "                            used twice gets _2, _3, ...\n"
                         "  Names with a path (Map\\as\\x.bmp) are texture names without data in the container.\n"
                         "  They only appear in names.txt, the pixels are in the .pid and .spz files.\n"
                         "  The directory must not exist or must be empty, otherwise nothing is written.\n"
                         "  --force writes into it anyway and overwrites files of the same name.\n");
}

// One file name for every entry, in the order of the directory:
// - an object is named like the object and gets ".object",
// - the blocks behind an object (geometry, mapping, material) belong to it and
//   are named "<object>.<kind>", for example "rex_head.geometry",
// - every other block is named by its key, for example "valuetable".
// A name with a path such as "Map\as\x.bmp" is a name like any other here. It
// becomes one file name, no folders are made, because the container has none.
static std::vector<std::string> MakeFileNames(const formats::CContainer& container)
{
    using formats::EBlockType;
    const auto IsType = [](std::uint32_t uType, EBlockType type) { return uType == static_cast<std::uint32_t>(type); };

    std::vector<std::string> vecResult;
    toolkit::CUniqueNames names;
    std::string strOwner;
    for (const auto& entry : container.GetEntries())
    {
        const std::uint32_t uType = entry.uType & 0xFFFFU;
        const std::string* pName = container.FindName(entry.uKey);
        char szKey[16];
        std::snprintf(szKey, sizeof(szKey), "%08X", entry.uKey);
        const std::string strKeyName = toolkit::MakeSafeName(pName != nullptr ? *pName : szKey);

        std::string strBase;
        if (IsType(uType, EBlockType::OBJECT))
        {
            strOwner = strKeyName;
            strBase = strOwner + ".object";
        }
        else if ((IsType(uType, EBlockType::GEOMETRY) || IsType(uType, EBlockType::MAPPING) ||
                  IsType(uType, EBlockType::MATERIAL)) &&
                 !strOwner.empty())
        {
            strBase = strOwner;
            strBase += '.';
            strBase += strKeyName;
        }
        else
        {
            strOwner.clear();
            strBase = strKeyName;
        }
        vecResult.push_back(names.Claim(strBase.empty() ? szKey : strBase) + ".bin");
    }
    return vecResult;
}

static bool WriteAll(const formats::CContainer& container, std::span<const std::uint8_t> unpacked,
                     const std::filesystem::path& directory)
{
    if (!tools::CreateFolder(directory / "blocks") || !tools::WriteFile(directory / "container.bin", unpacked))
    {
        return false;
    }

    std::string strNames;
    for (const auto& name : container.GetNames())
    {
        char szLine[64];
        std::snprintf(szLine, sizeof(szLine), "%08X\t%u\t", name.uKey, name.uUnknown8);
        strNames += szLine + name.strName + "\n";
    }
    if (!tools::WriteText(directory / "names.txt", strNames))
    {
        return false;
    }

    // The file names do not tell the order, type or key of a block, so
    // blocks.txt lists them: index, type, key, size and file.
    const std::vector<std::string> vecFiles = MakeFileNames(container);
    std::string strBlocks;
    std::size_t uIndex = 0;
    for (const auto& entry : container.GetEntries())
    {
        char szLine[64];
        std::snprintf(szLine, sizeof(szLine), "%zu\t%04X\t%08X\t%u\t", uIndex, entry.uType & 0xFFFFU, entry.uKey,
                      entry.uSize);
        strBlocks += szLine + vecFiles[uIndex] + "\n";
        if (!tools::WriteFile(directory / "blocks" / vecFiles[uIndex], container.GetData(entry)))
        {
            return false;
        }
        ++uIndex;
    }
    return tools::WriteText(directory / "blocks.txt", strBlocks);
}

static int Run(const tools::SArguments& arguments)
{
    if (arguments.szWriteTo != nullptr && !tools::CheckOutputFolder(arguments.szWriteTo, arguments.bForce))
    {
        return 1;
    }
    std::string strError;
    auto data = toolkit::ReadLevelData(arguments.szInput, strError);
    if (!data)
    {
        std::fprintf(stderr, "%s: %s\n", arguments.szInput, strError.c_str());
        return 1;
    }
    const std::vector<std::uint8_t> vecUnpacked = *data;
    const auto container = formats::CContainer::Parse(std::move(*data), strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", arguments.szInput, strError.c_str());
        return 1;
    }

    std::size_t uIndex = 0;
    for (const auto& entry : container->GetEntries())
    {
        const std::string* pName = container->FindName(entry.uKey);
        std::printf("%5zu  type %04X  key %08X  %8u bytes  %s\n", uIndex++, entry.uType & 0xFFFFU, entry.uKey,
                    entry.uSize, pName != nullptr ? pName->c_str() : "?");
    }
    std::printf("%zu blocks, %zu names\n", container->GetEntries().size(), container->GetNames().size());

    if (arguments.szWriteTo == nullptr)
    {
        return 0;
    }
    if (!WriteAll(*container, vecUnpacked, std::filesystem::path(arguments.szWriteTo)))
    {
        return 1;
    }
    std::printf("Written to %s\n", arguments.szWriteTo);
    return 0;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    return amber::tools::RunGuarded(
        [&]
        {
            amber::tools::SArguments arguments;
            if (!amber::tools::ParseArguments({pArguments, static_cast<std::size_t>(iArgumentCount)}, {}, arguments))
            {
                amber::PrintUsage();
                return 2;
            }
            return amber::Run(arguments);
        });
}
