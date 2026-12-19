/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    export_textures.cpp
 * Purpose: Command line tool that writes the textures of a level as PNG files.
 *          The pixels come from the .pid and .spz (or .swp) files next to the
 *          level file.
 *          Where a material names a texture, the file gets that name.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "cli.hpp"
#include "formats/text.hpp"
#include "formats/texture.hpp"
#include "toolkit/level.hpp"
#include "toolkit/textures.hpp"

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace amber
{

static void PrintUsage()
{
    std::fprintf(stderr, "Usage: amber_export_textures <file.grf> [--write <directory> [--force]]\n"
                         "\n"
                         "  Reads the textures of a level from <level>-130.pid and <level>-130.spz in the\n"
                         "  folder of the level file, or from the unpacked <level>-130.swp instead of the\n"
                         "  .spz. Without --write it only counts them.\n"
                         "  With --write the directory is created and receives:\n"
                         "    <name>.png          a texture that a material of the level names, for example\n"
                         "                        Map\\as\\AAlberto01b8.bmp becomes AAlberto01b8.png\n"
                         "    <id>.png            a texture that no material names, by its ID (hexadecimal)\n"
                         "    <name>_normal.png   the relief of a texture that has one\n"
                         "    index.txt           ID, size, bits, file name and texture name of every image\n"
                         "  Only the base images are written, not their smaller mipmaps. Transparent\n"
                         "  texels are transparent in the PNG. A name used twice gets the ID added.\n"
                         "  The directory must not exist or must be empty, otherwise nothing is written.\n"
                         "  --force writes into it anyway and overwrites files of the same name.\n");
}

static bool WritePng(const std::filesystem::path& path, const formats::SImage& image,
                     const std::vector<std::uint8_t>& vecPixels)
{
    const auto png = toolkit::TextureToPng(image, vecPixels);
    return png && tools::WriteFile(path, *png);
}

static int Run(const tools::SArguments& arguments)
{
    const char* szLevelPath = arguments.szInput;
    // The texture files are found by themselves; handing one over is a mistake
    // that would only end in a confusing message about missing files.
    const std::string strExtension = formats::ToLower(std::filesystem::path(szLevelPath).extension().string());
    if (strExtension == ".pid" || strExtension == ".spz" || strExtension == ".swp")
    {
        std::fprintf(stderr,
                     "'%s' is a texture file, not a level file. Give the .grf of the level, for example "
                     "'be.grf'. Its texture files are found next to it.\n",
                     szLevelPath);
        return 2;
    }
    if (arguments.szWriteTo != nullptr && !tools::CheckOutputFolder(arguments.szWriteTo, arguments.bForce))
    {
        return 1;
    }

    std::string strError;
    const auto container = toolkit::OpenLevel(szLevelPath, strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", szLevelPath, strError.c_str());
        return 1;
    }
    const std::vector<toolkit::STextureSlot> vecSlots = toolkit::CollectTextureSlots(*container);
    if (vecSlots.empty())
    {
        std::fprintf(stderr, "'%s' has no materials with textures, it is not the .grf of a level\n", szLevelPath);
        return 1;
    }
    const auto files = toolkit::LoadTextureFiles(szLevelPath, strError);
    if (!files)
    {
        std::fprintf(stderr, "%s\n", strError.c_str());
        return 1;
    }

    const toolkit::SLevelTextureList list =
        toolkit::ListLevelTextures(*files, vecSlots, toolkit::CollectDiffuseValues(*container));
    if (!list.startValue)
    {
        std::fprintf(stderr, "Warning: the textures cannot be matched to the materials, all are named by ID\n");
    }
    std::printf("%zu textures, %zu of them named by a material\n", list.vecTextures.size(), list.uNamed);
    if (arguments.szWriteTo == nullptr)
    {
        return 0;
    }

    const std::filesystem::path target(arguments.szWriteTo);
    if (!tools::CreateFolder(target))
    {
        return 1;
    }
    std::size_t uWritten = 0;
    std::size_t uNamed = 0;
    std::size_t uFailed = 0;
    std::string strIndex;
    for (const toolkit::SLevelTexture& texture : list.vecTextures)
    {
        const formats::STextureRecord& record = *texture.pRecord;
        const auto image = formats::DecodeTexture(files->directory, record, files->vecPixels, strError);
        if (!image)
        {
            std::fprintf(stderr, "Texture %08X: %s\n", record.uTextureId, strError.c_str());
            ++uFailed;
            continue;
        }
        if (!WritePng(target / (texture.strFileBase + ".png"), *image, image->vecRgba) ||
            (!image->vecNormals.empty() &&
             !WritePng(target / (texture.strFileBase + "_normal.png"), *image, image->vecNormals)))
        {
            return 1;
        }
        char szLine[96];
        std::snprintf(szLine, sizeof(szLine), "%08X\t%ux%u\t%u\t", record.uTextureId, image->uWidth, image->uHeight,
                      record.uBitsPerTexel);
        strIndex += szLine;
        strIndex += texture.strFileBase;
        strIndex += ".png\t";
        strIndex += texture.strName.empty() ? "-" : texture.strName.c_str();
        strIndex += '\n';
        ++uWritten;
        uNamed += texture.strName.empty() ? 0 : 1;
    }
    if (!tools::WriteText(target / "index.txt", strIndex))
    {
        return 1;
    }
    std::printf("%zu images written to %s (%zu named, %zu by ID", uWritten, arguments.szWriteTo, uNamed,
                uWritten - uNamed);
    std::printf(uFailed > 0 ? ", %zu could not be decoded)\n" : ")\n", uFailed);
    return uFailed > 0 ? 1 : 0;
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
