/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    container_roundtrip.cpp
 * Purpose: Developer tool that proves the container writer and the SZDD packer:
 *          it reads .scn and .grf files, builds each container again, packs
 *          the .grf files again and compares the results byte by byte with the
 *          originals. It only prints, it never writes game data to disk.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/szdd.hpp"
#include "toolkit/files.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <utility>
#include <vector>

namespace amber
{

// Prints whether both are equal, and where they first differ if not.
static bool Compare(const char* szPath, const char* szWhat, const std::vector<std::uint8_t>& vecOriginal,
                    const std::vector<std::uint8_t>& vecBuilt)
{
    const auto [itOriginal, itBuilt] =
        std::mismatch(vecOriginal.begin(), vecOriginal.end(), vecBuilt.begin(), vecBuilt.end());
    if (itOriginal == vecOriginal.end() && itBuilt == vecBuilt.end())
    {
        return true;
    }
    std::printf("%s: %s DIFFERENT, first difference at offset %zu (original %zu bytes, built %zu bytes)\n", szPath,
                szWhat, static_cast<std::size_t>(itOriginal - vecOriginal.begin()), vecOriginal.size(),
                vecBuilt.size());
    return false;
}

// Returns true if the file was built identically, a packed file also packed.
static bool CheckFile(const char* szPath)
{
    // Read without unpacking: the packed file is compared as well.
    auto data = toolkit::ReadWholeFile(szPath);
    if (!data)
    {
        std::fprintf(stderr, "%s: cannot read\n", szPath);
        return false;
    }

    std::string strError;
    std::vector<std::uint8_t> vecPacked;
    if (formats::IsSzdd(*data))
    {
        auto unpacked = formats::UnpackSzdd(*data, strError);
        if (!unpacked)
        {
            std::fprintf(stderr, "%s: %s\n", szPath, strError.c_str());
            return false;
        }
        vecPacked = std::move(*data);
        data = std::move(unpacked);
    }
    const std::vector<std::uint8_t> vecOriginal = *data;

    const auto container = formats::CContainer::Parse(std::move(*data), strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", szPath, strError.c_str());
        return false;
    }
    const auto vecBlocks = container->GetBlocks();
    const auto built = formats::BuildContainer(vecBlocks, container->GetNames(), strError);
    if (!built)
    {
        std::fprintf(stderr, "%s: build failed: %s\n", szPath, strError.c_str());
        return false;
    }

    bool bIdentical = Compare(szPath, "container", vecOriginal, *built);
    std::size_t uPackedSize = 0;
    if (!vecPacked.empty())
    {
        const auto repacked = formats::PackSzdd(vecOriginal, strError);
        if (!repacked)
        {
            std::fprintf(stderr, "%s: pack failed: %s\n", szPath, strError.c_str());
            return false;
        }
        bIdentical = Compare(szPath, "packed file", vecPacked, *repacked) && bIdentical;
        uPackedSize = vecPacked.size();
    }
    if (bIdentical)
    {
        std::printf("%s: identical, %zu bytes (%zu packed), %zu blocks, %zu names\n", szPath, vecOriginal.size(),
                    uPackedSize, vecBlocks.size(), container->GetNames().size());
    }
    return bIdentical;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    if (iArgumentCount < 2)
    {
        std::fprintf(stderr, "Usage: amber_container_roundtrip <file.scn|file.grf>...\n");
        return 2;
    }
    try
    {
        int iFailed = 0;
        for (int i = 1; i < iArgumentCount; ++i)
        {
            iFailed += amber::CheckFile(pArguments[i]) ? 0 : 1;
        }
        return iFailed == 0 ? 0 : 1;
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
