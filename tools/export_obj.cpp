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

#include "formats/binary_read.hpp"
#include "formats/container.hpp"
#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/material.hpp"
#include "formats/obj_export.hpp"
#include "formats/szdd.hpp"
#include "formats/triangle_model.hpp"
#include "output_files.hpp"
#include "read_file.hpp"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace amber
{

// Positions of the block IDs in an object block, see docs/formats/container.md.
constexpr std::size_t OBJECT_GEOMETRY_OFFSET = 4;
constexpr std::size_t OBJECT_MAPPING_OFFSET = 8;
constexpr std::size_t OBJECT_SIZE = 28;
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
                 "  as seen from the models folder). Write the pictures there with\n"
                 "      amber_export_textures <file.grf> --write <directory>/textures\n"
                 "  The coordinates keep the axes of the game (Z up) and are not scaled. The faces\n"
                 "  keep their order of corners and the texture coordinates are not changed.\n"
                 "  The directory must not exist or must be empty, otherwise nothing is written.\n"
                 "  --force writes into it anyway and overwrites files of the same name.\n",
                 DEFAULT_TEXTURE_FOLDER);
}

static std::string ToLower(std::string strText)
{
    for (char& c : strText)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return strText;
}

static const formats::SContainerEntry* FindBlock(const formats::CContainer& container, std::uint32_t uId,
                                                 formats::EBlockType type)
{
    const formats::SContainerEntry* pEntry = container.FindById(uId);
    return pEntry != nullptr && pEntry->uType == static_cast<std::uint32_t>(type) ? pEntry : nullptr;
}

// The slots of a material as the MTL file lists them. Empty if the material
// cannot be read.
static std::vector<formats::SObjSlot> ReadSlots(const formats::CContainer& container, std::uint32_t uMaterialId,
                                                const std::string& strTextureFolder)
{
    std::vector<formats::SObjSlot> vecSlots;
    const formats::SContainerEntry* pEntry = FindBlock(container, uMaterialId, formats::EBlockType::MATERIAL);
    std::string strError;
    const auto material =
        pEntry != nullptr ? formats::ParseMaterial(container.GetData(*pEntry), strError) : std::nullopt;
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
            objSlot.strTexture = strTextureFolder + "/" + tools::TextureFileBase(*pName) + ".png";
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
    std::string strName;
    std::string strObj;
    // Empty if the object has no material.
    std::string strMtl;
};

// Returns nothing if the object has no model that is understood.
static std::optional<SModelFiles> ConvertObject(const formats::CContainer& container,
                                                const formats::SContainerEntry& object, const std::string& strFileBase,
                                                const std::string& strTextureFolder)
{
    const std::string* pName = container.FindName(object.uKey);
    if (pName == nullptr || object.uSize < OBJECT_SIZE)
    {
        return std::nullopt;
    }
    const std::span<const std::uint8_t> objectData = container.GetData(object);
    const formats::SContainerEntry* pGeometry =
        FindBlock(container, formats::ReadU32(objectData, OBJECT_GEOMETRY_OFFSET), formats::EBlockType::GEOMETRY);
    if (pGeometry == nullptr)
    {
        return std::nullopt;
    }

    std::string strError;
    std::optional<formats::SMapping> mapping;
    const formats::SContainerEntry* pMapping =
        FindBlock(container, formats::ReadU32(objectData, OBJECT_MAPPING_OFFSET), formats::EBlockType::MAPPING);
    if (pMapping != nullptr)
    {
        mapping = formats::ParseMapping(container.GetData(*pMapping), strError);
    }

    // A polygon model names its material itself, the same one the mapping names.
    const std::span<const std::uint8_t> geometryData = container.GetData(*pGeometry);
    const auto polygons = formats::ParseGeometry(geometryData, strError);
    const auto triangles = polygons ? std::nullopt : formats::ParseTriangleModel(geometryData, strError);
    if (!polygons && !triangles)
    {
        return std::nullopt;
    }
    const std::uint32_t uMaterialId = mapping ? mapping->uMaterialId : (polygons ? polygons->uMaterialId : 0);
    const std::vector<formats::SObjSlot> vecSlots = ReadSlots(container, uMaterialId, strTextureFolder);

    SModelFiles files;
    files.strName = *pName;
    const std::string strMtlFile = vecSlots.empty() ? std::string() : strFileBase + ".mtl";
    if (polygons)
    {
        files.strObj = formats::BuildObj(*polygons, *pName, strMtlFile);
    }
    else
    {
        files.strObj = formats::BuildObj(*triangles, mapping ? &*mapping : nullptr, *pName, strMtlFile);
    }
    if (!vecSlots.empty())
    {
        files.strMtl = formats::BuildMtl(vecSlots);
    }
    return files;
}

static int Run(const char* szLevelPath, const char* szWriteTo, bool bForce, const char* szObject,
               const std::string& strTextureFolder)
{
    if (szWriteTo != nullptr)
    {
        std::string strReason;
        if (!tools::IsUsableTarget(std::filesystem::path(szWriteTo), bForce, strReason))
        {
            std::fprintf(stderr, "'%s' %s, nothing written.\n", szWriteTo, strReason.c_str());
            return 1;
        }
    }

    auto data = tools::ReadFile(szLevelPath);
    if (!data)
    {
        std::fprintf(stderr, "Cannot read '%s'\n", szLevelPath);
        return 1;
    }
    std::string strError;
    if (formats::IsSzdd(*data))
    {
        auto unpacked = formats::UnpackSzdd(*data, strError);
        if (!unpacked)
        {
            std::fprintf(stderr, "%s: %s\n", szLevelPath, strError.c_str());
            return 1;
        }
        data = std::move(unpacked);
    }
    const auto container = formats::CContainer::Parse(std::move(*data), strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", szLevelPath, strError.c_str());
        return 1;
    }

    const std::string strWanted = szObject != nullptr ? ToLower(szObject) : std::string();
    const std::filesystem::path modelsFolder = std::filesystem::path(szWriteTo != nullptr ? szWriteTo : "") / "models";
    bool bFolderMade = false;
    std::unordered_set<std::string> usedFiles;
    std::size_t uObjects = 0;
    std::size_t uConverted = 0;
    std::size_t uSkipped = 0;
    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::OBJECT))
        {
            continue;
        }
        const std::string* pName = container->FindName(entry.uKey);
        if (!strWanted.empty() && (pName == nullptr || ToLower(*pName) != strWanted))
        {
            continue;
        }
        ++uObjects;

        // The file name is chosen before the conversion, so that it stays the same
        // for an object whatever is written.
        std::string strBase = pName != nullptr ? tools::MakeSafeName(*pName) : std::string();
        if (strBase.empty())
        {
            char szKey[16];
            std::snprintf(szKey, sizeof(szKey), "%08X", entry.uKey);
            strBase = szKey;
        }
        std::string strUnique = strBase;
        for (unsigned uCount = 2; !usedFiles.insert(ToLower(strUnique)).second; ++uCount)
        {
            strUnique = strBase + "_" + std::to_string(uCount);
        }

        const auto files = ConvertObject(*container, entry, strUnique, strTextureFolder);
        if (!files)
        {
            ++uSkipped;
            continue;
        }
        ++uConverted;
        if (szWriteTo == nullptr)
        {
            continue;
        }
        if (!bFolderMade)
        {
            if (!tools::CreateDirectories(modelsFolder))
            {
                return 1;
            }
            bFolderMade = true;
        }
        // The first failure ends the run, so that a full disk gives one message.
        if (!tools::WriteText(modelsFolder / (strUnique + ".obj"), files->strObj) ||
            (!files->strMtl.empty() && !tools::WriteText(modelsFolder / (strUnique + ".mtl"), files->strMtl)))
        {
            return 1;
        }
    }

    if (uObjects == 0)
    {
        std::fprintf(stderr,
                     strWanted.empty() ? "'%s' contains no objects, it is not the .grf of a level\n"
                                       : "'%s' contains no object of this name\n",
                     szLevelPath);
        return 1;
    }
    std::printf("%zu objects, %zu models %s, %zu without a model that is understood\n", uObjects, uConverted,
                szWriteTo != nullptr ? "written" : "could be written", uSkipped);
    if (szWriteTo != nullptr)
    {
        std::printf("Written to %s\n", modelsFolder.string().c_str());
    }
    return 0;
}

} // namespace amber

int main(int iArgumentCount, char** pArguments)
{
    const char* szPath = nullptr;
    const char* szWriteTo = nullptr;
    const char* szObject = nullptr;
    const char* szTextures = amber::DEFAULT_TEXTURE_FOLDER;
    bool bForce = false;
    for (int i = 1; i < iArgumentCount; ++i)
    {
        const bool bHasValue = i + 1 < iArgumentCount;
        if (std::strcmp(pArguments[i], "--write") == 0 && bHasValue && szWriteTo == nullptr)
        {
            szWriteTo = pArguments[++i];
        }
        else if (std::strcmp(pArguments[i], "--object") == 0 && bHasValue && szObject == nullptr)
        {
            szObject = pArguments[++i];
        }
        else if (std::strcmp(pArguments[i], "--textures") == 0 && bHasValue)
        {
            szTextures = pArguments[++i];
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
        std::string strTextures = szTextures;
        // A texture folder with a trailing separator would double it in the MTL file.
        while (strTextures.size() > 1 && (strTextures.back() == '/' || strTextures.back() == '\\'))
        {
            strTextures.pop_back();
        }
        return amber::Run(szPath, szWriteTo, bForce, szObject, strTextures);
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
