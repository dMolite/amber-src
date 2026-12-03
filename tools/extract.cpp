/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    extract.cpp
 * Purpose: Command line tool that unpacks a .scn or .grf file. Without --write
 *          it only lists the blocks. With --write it writes the unpacked
 *          container, every block and the name table into a directory.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/szdd.hpp"
#include "read_file.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <system_error>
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
                         "    NNNNN_TTTT_KKKKKKKK.bin one file per block: index, type, key (hexadecimal)\n"
                         "  The directory must not exist or must be empty, otherwise nothing is written.\n"
                         "  --force writes into it anyway and overwrites files of the same name.\n");
}

// Reports the file on stderr if it cannot be written completely.
static bool WriteFile(const std::filesystem::path& path, std::span<const std::uint8_t> data)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
    if (!file)
    {
        std::fprintf(stderr, "Cannot write '%s', the directory may be incomplete\n", path.string().c_str());
        return false;
    }
    return true;
}

static bool WriteAll(const formats::CContainer& container, std::span<const std::uint8_t> unpacked,
                     const std::filesystem::path& directory)
{
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error)
    {
        std::fprintf(stderr, "Cannot create '%s': %s\n", directory.string().c_str(), error.message().c_str());
        return false;
    }
    // The first failure ends the run, so that a full disk or a read-only
    // directory gives one message and not thousands.
    if (!WriteFile(directory / "container.bin", unpacked))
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
    if (!WriteFile(directory / "names.txt", {reinterpret_cast<const std::uint8_t*>(strNames.data()), strNames.size()}))
    {
        return false;
    }

    std::size_t uIndex = 0;
    for (const auto& entry : container.GetEntries())
    {
        char szFile[64];
        std::snprintf(szFile, sizeof(szFile), "%05zu_%04X_%08X.bin", uIndex++, entry.uType & 0xFFFFU, entry.uKey);
        if (!WriteFile(directory / szFile, container.GetData(entry)))
        {
            return false;
        }
    }
    return true;
}

// True if the path can receive the files: it does not exist, is an empty
// directory, or (only with bForce) a directory with content. Says why not in
// strReason.
static bool IsUsableTarget(const std::filesystem::path& path, bool bForce, std::string& strReason)
{
    std::error_code error;
    if (!std::filesystem::exists(path, error))
    {
        return true;
    }
    if (!std::filesystem::is_directory(path, error))
    {
        strReason = "exists and is not a directory";
        return false;
    }
    const bool bEmpty = std::filesystem::is_empty(path, error);
    if (error)
    {
        strReason = "cannot be read: " + error.message();
        return false;
    }
    if (!bEmpty && !bForce)
    {
        strReason = "is not empty (--force writes into it anyway)";
        return false;
    }
    return true;
}

static int Run(const char* szPath, const char* szWriteTo, bool bForce)
{
    if (szWriteTo != nullptr)
    {
        std::string strReason;
        if (!IsUsableTarget(std::filesystem::path(szWriteTo), bForce, strReason))
        {
            std::fprintf(stderr, "'%s' %s, nothing written.\n", szWriteTo, strReason.c_str());
            return 1;
        }
    }
    auto data = tools::ReadFile(szPath);
    if (!data)
    {
        std::fprintf(stderr, "Cannot read '%s'\n", szPath);
        return 1;
    }
    std::string strError;
    if (formats::IsSzdd(*data))
    {
        auto unpacked = formats::UnpackSzdd(*data, strError);
        if (!unpacked)
        {
            std::fprintf(stderr, "%s: %s\n", szPath, strError.c_str());
            return 1;
        }
        data = std::move(unpacked);
    }
    const std::vector<std::uint8_t> vecUnpacked = *data;
    const auto container = formats::CContainer::Parse(std::move(*data), strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", szPath, strError.c_str());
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

    if (szWriteTo == nullptr)
    {
        return 0;
    }
    if (!WriteAll(*container, vecUnpacked, std::filesystem::path(szWriteTo)))
    {
        // WriteAll has already said what went wrong.
        return 1;
    }
    std::printf("Written to %s\n", szWriteTo);
    return 0;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    const char* szPath = nullptr;
    const char* szWriteTo = nullptr;
    bool bForce = false;
    for (int i = 1; i < iArgumentCount; ++i)
    {
        if (std::strcmp(pArguments[i], "--write") == 0 && i + 1 < iArgumentCount && szWriteTo == nullptr)
        {
            szWriteTo = pArguments[++i];
        }
        else if (std::strcmp(pArguments[i], "--force") == 0)
        {
            bForce = true;
        }
        else if (szPath == nullptr && pArguments[i][0] != '-')
        {
            szPath = pArguments[i];
        }
        else
        {
            amber::PrintUsage();
            return 2;
        }
    }
    if (szPath == nullptr)
    {
        amber::PrintUsage();
        return 2;
    }
    try
    {
        return amber::Run(szPath, szWriteTo, bForce);
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
