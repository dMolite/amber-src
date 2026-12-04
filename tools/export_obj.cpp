/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    export_obj.cpp
 * Purpose: Command line tool that writes the models of a level as OBJ files
 *          with MTL files, one pair per object. The MTL files point to the PNG
 *          files that amber_export_textures writes.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "cli.hpp"
#include "formats/obj_export.hpp"
#include "formats/text.hpp"
#include "toolkit/file_names.hpp"
#include "toolkit/level.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace amber
{

constexpr const char* DEFAULT_TEXTURE_FOLDER = "../textures";

static void PrintUsage()
{
    std::fprintf(stderr,
                 "Usage: amber_export_obj <file.grf> [--write <directory> [--force]] [--object <name>]\n"
                 "                        [--textures <path>]\n"
                 "\n"
                 "  Without --write it only counts the models of the level.\n"
                 "  With --write the directory <directory>/models is created. It receives one\n"
                 "  <object>.obj and one <object>.mtl for every object whose model is understood.\n"
                 "  --object only writes the object of this name (compared without case).\n"
                 "  --textures is the folder the MTL files name for the pictures (default %s,\n"
                 "  as seen from the models folder, without spaces). Write the pictures there with\n"
                 "      amber_export_textures <file.grf> --write <directory>/textures\n"
                 "  Spaces in object names become '_' in the file names, as OBJ and MTL files\n"
                 "  cannot name files with spaces.\n"
                 "  The coordinates keep the axes of the game (Z up) and are not scaled. The faces\n"
                 "  keep their order of corners and the texture coordinates are not changed.\n"
                 "  The directory must not exist or must be empty, otherwise nothing is written.\n"
                 "  --force writes into it anyway and overwrites files of the same name.\n",
                 DEFAULT_TEXTURE_FOLDER);
}

// The slots of the material as the MTL file lists them. Empty without material.
static std::vector<formats::SObjSlot> ReadSlots(const formats::CContainer& container, std::uint32_t uMaterialId,
                                                const std::string& strTextureFolder)
{
    std::vector<formats::SObjSlot> vecSlots;
    const auto material = toolkit::ReadMaterial(container, uMaterialId);
    if (!material)
    {
        return vecSlots;
    }
    constexpr float MAX_CHANNEL = 255.0F;
    for (const formats::SMaterialSlot& slot : material->vecSlots)
    {
        formats::SObjSlot objSlot;
        const std::string* pName = container.FindName(slot.uTextureKeys[0]);
        if (pName != nullptr && !pName->empty())
        {
            objSlot.strTexture = strTextureFolder + "/" + toolkit::TextureFileBase(*pName) + ".png";
        }
        for (std::size_t i = 0; i < objSlot.colour.size(); ++i)
        {
            objSlot.colour[i] = static_cast<float>(slot.uColour[i]) / MAX_CHANNEL;
        }
        vecSlots.push_back(std::move(objSlot));
    }
    return vecSlots;
}

struct SModelFiles
{
    std::string strObj;
    // Empty if the object has no material.
    std::string strMtl;
};

// Returns nothing if the object has no model that is understood.
static std::optional<SModelFiles> ConvertObject(const formats::CContainer& container,
                                                const formats::SContainerEntry& object, const std::string& strName,
                                                const std::string& strFileBase, const std::string& strTextureFolder)
{
    const auto model = toolkit::ReadObjectModel(container, object);
    if (!model)
    {
        return std::nullopt;
    }
    const std::vector<formats::SObjSlot> vecSlots =
        model->mapping ? ReadSlots(container, model->mapping->uMaterialId, strTextureFolder)
                       : std::vector<formats::SObjSlot>();
    const std::string strMtlFile = vecSlots.empty() ? std::string() : strFileBase + ".mtl";

    SModelFiles files;
    files.strObj = model->polygons ? formats::BuildObj(*model->polygons, strName, strMtlFile)
                                   : formats::BuildObj(*model->triangles, model->mapping ? &*model->mapping : nullptr,
                                                       strName, strMtlFile);
    if (!vecSlots.empty())
    {
        files.strMtl = formats::BuildMtl(vecSlots);
    }
    return files;
}

static int Run(const tools::SArguments& arguments)
{
    if (arguments.szWriteTo != nullptr && !tools::CheckOutputFolder(arguments.szWriteTo, arguments.bForce))
    {
        return 1;
    }
    std::string strError;
    const auto container = toolkit::OpenLevel(arguments.szInput, strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", arguments.szInput, strError.c_str());
        return 1;
    }

    // A texture folder with a trailing separator would double it in the MTL file.
    const char* szTextures = arguments.Get("--textures");
    std::string strTextureFolder = szTextures != nullptr ? szTextures : DEFAULT_TEXTURE_FOLDER;
    while (strTextureFolder.size() > 1 && (strTextureFolder.back() == '/' || strTextureFolder.back() == '\\'))
    {
        strTextureFolder.pop_back();
    }
    // The MTL file cannot name a picture whose path has a space.
    if (strTextureFolder.find(' ') != std::string::npos)
    {
        std::fprintf(stderr,
                     "The texture path '%s' contains a space. MTL files cannot name such paths, choose one "
                     "without spaces, nothing written.\n",
                     strTextureFolder.c_str());
        return 2;
    }
    const char* szObject = arguments.Get("--object");
    const std::string_view strWanted = szObject != nullptr ? szObject : "";
    const std::filesystem::path modelsFolder =
        std::filesystem::path(arguments.szWriteTo != nullptr ? arguments.szWriteTo : "") / "models";

    bool bFolderMade = false;
    toolkit::CUniqueNames fileNames;
    std::size_t uObjects = 0;
    std::size_t uConverted = 0;
    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::OBJECT))
        {
            continue;
        }
        const std::string* pName = container->FindName(entry.uKey);
        char szKey[16];
        std::snprintf(szKey, sizeof(szKey), "%08X", entry.uKey);
        const std::string strName = pName != nullptr ? *pName : szKey;
        if (!strWanted.empty() && !formats::EqualsIgnoringCase(strName, strWanted))
        {
            continue;
        }
        ++uObjects;

        // The file name is chosen before the conversion, so that it stays the same
        // for an object whatever is written.
        const std::string strSafe = toolkit::MakeReferenceName(strName);
        const std::string strFileBase = fileNames.Claim(strSafe.empty() ? szKey : strSafe);
        const auto files = ConvertObject(*container, entry, strName, strFileBase, strTextureFolder);
        if (!files)
        {
            continue;
        }
        ++uConverted;
        if (arguments.szWriteTo == nullptr)
        {
            continue;
        }
        if (!bFolderMade && !tools::CreateFolder(modelsFolder))
        {
            return 1;
        }
        bFolderMade = true;
        if (!tools::WriteText(modelsFolder / (strFileBase + ".obj"), files->strObj) ||
            (!files->strMtl.empty() && !tools::WriteText(modelsFolder / (strFileBase + ".mtl"), files->strMtl)))
        {
            return 1;
        }
    }

    if (uObjects == 0)
    {
        std::fprintf(stderr,
                     strWanted.empty() ? "'%s' contains no objects, it is not the .grf of a level\n"
                                       : "'%s' contains no object of this name\n",
                     arguments.szInput);
        return 1;
    }
    std::printf("%zu objects, %zu models %s, %zu without a model that is understood\n", uObjects, uConverted,
                arguments.szWriteTo != nullptr ? "written" : "could be written", uObjects - uConverted);
    if (arguments.szWriteTo != nullptr)
    {
        std::printf("Written to %s\n", modelsFolder.string().c_str());
    }
    return 0;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    return amber::tools::RunGuarded(
        [&]
        {
            amber::tools::SArguments arguments;
            if (!amber::tools::ParseArguments({pArguments, static_cast<std::size_t>(iArgumentCount)},
                                              {"--object", "--textures"}, arguments))
            {
                amber::PrintUsage();
                return 2;
            }
            return amber::Run(arguments);
        });
}
