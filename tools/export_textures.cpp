/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    export_textures.cpp
 * Purpose: Command line tool that writes the textures of a level as PNG files.
 *          The pixels come from the .pid and .spz files next to the level file.
 *          Where a material names a texture, the file gets that name.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/container.hpp"
#include "formats/material.hpp"
#include "formats/png_write.hpp"
#include "formats/szdd.hpp"
#include "formats/texture.hpp"
#include "formats/value_table.hpp"
#include "output_files.hpp"
#include "read_file.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace amber
{

static void PrintUsage()
{
    std::fprintf(stderr, "Usage: amber_export_textures <file.grf> [--write <directory> [--force]]\n"
                         "\n"
                         "  Reads the textures of a level from <level>-130.pid and <level>-130.spz in the\n"
                         "  folder of the level file. Without --write it only counts them.\n"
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

static std::string ToLower(std::string strText)
{
    for (char& c : strText)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return strText;
}

// Finds a file in the directory whatever its case, so that this also works on
// systems where the case of file names counts.
static std::optional<std::filesystem::path> FindFile(const std::filesystem::path& directory,
                                                     const std::string& strFileName)
{
    std::error_code error;
    const std::string strWanted = ToLower(strFileName);
    for (const auto& entry : std::filesystem::directory_iterator(directory, error))
    {
        if (ToLower(entry.path().filename().string()) == strWanted)
        {
            return entry.path();
        }
    }
    return std::nullopt;
}

static std::optional<std::vector<std::uint8_t>> ReadLevelFile(const std::string& strPath, std::string& strError)
{
    auto data = tools::ReadFile(strPath.c_str());
    if (!data)
    {
        strError = "cannot read '" + strPath + "'";
        return std::nullopt;
    }
    if (formats::IsSzdd(*data))
    {
        return formats::UnpackSzdd(*data, strError);
    }
    return data;
}

// What the materials of the level know about its textures.
struct SMaterialNames
{
    // First names of slots that have no third texture.
    std::vector<std::string> vecPlainNames;
    // Pairs of the first and the third name of every slot that names a texture.
    std::vector<std::pair<std::string, std::string>> vecSlots;
    // All values of the property "Diffuse" in the value table.
    std::vector<float> vecDiffuse;
};

static SMaterialNames CollectMaterialNames(const formats::CContainer& container)
{
    SMaterialNames names;
    for (const auto& entry : container.GetEntries())
    {
        const std::uint32_t uType = entry.uType;
        std::string strError;
        if (uType == static_cast<std::uint32_t>(formats::EBlockType::MATERIAL))
        {
            const auto material = formats::ParseMaterial(container.GetData(entry), strError);
            if (!material)
            {
                continue;
            }
            for (const auto& slot : material->vecSlots)
            {
                const std::string* pFirst = container.FindName(slot.uTextureKeys[0]);
                const std::string* pThird = container.FindName(slot.uTextureKeys[2]);
                if (pFirst == nullptr || pFirst->empty())
                {
                    continue;
                }
                const std::string strThird = pThird != nullptr ? *pThird : std::string();
                if (strThird.empty())
                {
                    names.vecPlainNames.push_back(*pFirst);
                }
                names.vecSlots.emplace_back(*pFirst, strThird);
            }
        }
        else if (uType == static_cast<std::uint32_t>(formats::EBlockType::VALUE_TABLE))
        {
            const auto table = formats::ParseValueTable(container.GetData(entry), strError);
            if (!table)
            {
                continue;
            }
            for (const auto& value : table->vecValues)
            {
                const auto* pNumber = std::get_if<float>(&value.content);
                if (pNumber != nullptr && table->vecStrings[value.uName].strText == "Diffuse" &&
                    std::find(names.vecDiffuse.begin(), names.vecDiffuse.end(), *pNumber) == names.vecDiffuse.end())
                {
                    names.vecDiffuse.push_back(*pNumber);
                }
            }
        }
    }
    return names;
}

// Texture ID to the name of the first texture of a slot that leads to it. Every
// ID is only kept once, the first slot that finds it names it.
static std::map<std::uint32_t, std::string>
NameTextures(const SMaterialNames& names, const std::unordered_set<std::uint32_t>& ids, std::uint32_t uStartValue)
{
    std::vector<float> vecSuffixes = names.vecDiffuse;
    vecSuffixes.insert(vecSuffixes.end(), {1.0F, 0.0F});
    std::map<std::uint32_t, std::string> result;
    for (const auto& [strFirst, strThird] : names.vecSlots)
    {
        for (const float flSuffix : vecSuffixes)
        {
            const std::uint32_t uId = formats::ComputeTextureId(strFirst, strThird, flSuffix, uStartValue);
            if (ids.contains(uId))
            {
                result.emplace(uId, strFirst);
            }
        }
    }
    return result;
}

// "Map\as\X.bmp" becomes "X": the part after the last separator, without the
// extension, usable as a file name.
static std::string TextureFileBase(const std::string& strName)
{
    const std::size_t uSeparator = strName.find_last_of("/\\");
    std::string strFile = uSeparator == std::string::npos ? strName : strName.substr(uSeparator + 1);
    const std::size_t uDot = strFile.find_last_of('.');
    if (uDot != std::string::npos && uDot > 0)
    {
        strFile.resize(uDot);
    }
    return tools::MakeSafeName(strFile);
}

static std::string HexId(std::uint32_t uId)
{
    char szId[16];
    std::snprintf(szId, sizeof(szId), "%08X", uId);
    return szId;
}

struct SExportResult
{
    std::size_t uWritten = 0;
    std::size_t uNamed = 0;
    std::size_t uFailed = 0;
};

// The game stores the rows from bottom to top, a PNG starts with the top row. So
// the rows are written in reverse order. In the relief the y axis then points up
// in the picture.
static bool WriteImage(const std::filesystem::path& path, const formats::SImage& image,
                       const std::vector<std::uint8_t>& vecPixels)
{
    const std::size_t uRowBytes = static_cast<std::size_t>(image.uWidth) * 4;
    std::vector<std::uint8_t> vecTopDown;
    vecTopDown.reserve(vecPixels.size());
    for (std::size_t uRow = image.uHeight; uRow > 0 && vecPixels.size() >= uRow * uRowBytes; --uRow)
    {
        const auto itRow = vecPixels.begin() + static_cast<std::ptrdiff_t>((uRow - 1) * uRowBytes);
        vecTopDown.insert(vecTopDown.end(), itRow, itRow + static_cast<std::ptrdiff_t>(uRowBytes));
    }
    const auto png = formats::BuildPng(image.uWidth, image.uHeight, vecTopDown);
    return png && tools::WriteFile(path, *png);
}

static int Run(const char* szLevelPath, const char* szWriteTo, bool bForce)
{
    // The texture files are found by themselves; handing one over is a mistake
    // that would only end in a confusing message about missing files.
    const std::string strExtension = ToLower(std::filesystem::path(szLevelPath).extension().string());
    if (strExtension == ".pid" || strExtension == ".spz")
    {
        std::fprintf(stderr,
                     "'%s' is a texture file, not a level file. Give the .grf of the level, for example "
                     "'be.grf'. Its texture files are found next to it.\n",
                     szLevelPath);
        return 2;
    }
    if (szWriteTo != nullptr)
    {
        std::string strReason;
        if (!tools::IsUsableTarget(std::filesystem::path(szWriteTo), bForce, strReason))
        {
            std::fprintf(stderr, "'%s' %s, nothing written.\n", szWriteTo, strReason.c_str());
            return 1;
        }
    }

    std::string strError;
    auto levelData = ReadLevelFile(szLevelPath, strError);
    if (!levelData)
    {
        std::fprintf(stderr, "%s: %s\n", szLevelPath, strError.c_str());
        return 1;
    }
    const auto container = formats::CContainer::Parse(std::move(*levelData), strError);
    if (!container)
    {
        std::fprintf(stderr, "%s: %s\n", szLevelPath, strError.c_str());
        return 1;
    }
    const SMaterialNames materialNames = CollectMaterialNames(*container);
    if (materialNames.vecSlots.empty())
    {
        std::fprintf(stderr, "'%s' has no materials with textures, it is not the .grf of a level\n", szLevelPath);
        return 1;
    }

    const std::filesystem::path levelPath(szLevelPath);
    std::filesystem::path directory = levelPath.parent_path();
    if (directory.empty())
    {
        directory = ".";
    }
    const std::string strBase = levelPath.stem().string() + "-130";
    const auto pidPath = FindFile(directory, strBase + ".pid");
    const auto spzPath = FindFile(directory, strBase + ".spz");
    if (!pidPath || !spzPath)
    {
        std::fprintf(stderr, "'%s.pid' and '%s.spz' are not in '%s'\n", strBase.c_str(), strBase.c_str(),
                     directory.string().c_str());
        return 1;
    }
    const auto pidData = tools::ReadFile(pidPath->string().c_str());
    const auto spzData = tools::ReadFile(spzPath->string().c_str());
    if (!pidData || !spzData)
    {
        std::fprintf(stderr, "Cannot read the texture files of '%s'\n", szLevelPath);
        return 1;
    }
    const auto textureDirectory = formats::ParseTextureDirectory(*pidData, strError);
    if (!textureDirectory)
    {
        std::fprintf(stderr, "%s: %s\n", pidPath->string().c_str(), strError.c_str());
        return 1;
    }
    const auto vecPixels = formats::UnpackTextureData(*spzData, strError);
    if (!vecPixels)
    {
        std::fprintf(stderr, "%s: %s\n", spzPath->string().c_str(), strError.c_str());
        return 1;
    }

    // The base images, in the order of the directory. Mipmaps have their own
    // records with the same ID and are left out.
    std::vector<const formats::STextureRecord*> vecBase;
    std::unordered_set<std::uint32_t> ids;
    for (const auto& record : textureDirectory->vecRecords)
    {
        if (record.uMipSize == 0 && ids.insert(record.uTextureId).second)
        {
            vecBase.push_back(&record);
        }
    }

    std::map<std::uint32_t, std::string> idNames;
    const auto uStartValue = formats::RecoverTextureStartValue(materialNames.vecPlainNames,
                                                               std::vector<std::uint32_t>(ids.begin(), ids.end()));
    if (uStartValue)
    {
        idNames = NameTextures(materialNames, ids, *uStartValue);
    }
    else
    {
        std::fprintf(stderr, "Warning: the textures cannot be matched to the materials, all are named by ID\n");
    }
    std::printf("%zu textures, %zu of them named by a material\n", vecBase.size(), idNames.size());
    if (szWriteTo == nullptr)
    {
        return 0;
    }

    const std::filesystem::path target(szWriteTo);
    if (!tools::CreateDirectories(target))
    {
        return 1;
    }
    SExportResult result;
    std::string strIndex;
    std::unordered_set<std::string> usedFiles;
    for (const formats::STextureRecord* pRecord : vecBase)
    {
        const auto itName = idNames.find(pRecord->uTextureId);
        const std::string strName = itName != idNames.end() ? itName->second : std::string();
        std::string strFile = strName.empty() ? HexId(pRecord->uTextureId) : TextureFileBase(strName);
        if (strFile.empty() || !usedFiles.insert(ToLower(strFile)).second)
        {
            if (!strFile.empty())
            {
                strFile += '_';
            }
            strFile += HexId(pRecord->uTextureId);
            usedFiles.insert(ToLower(strFile));
        }

        const auto image = formats::DecodeTexture(*textureDirectory, *pRecord, *vecPixels, strError);
        char szLine[96];
        if (!image)
        {
            std::fprintf(stderr, "Texture %s: %s\n", HexId(pRecord->uTextureId).c_str(), strError.c_str());
            ++result.uFailed;
            continue;
        }
        if (!WriteImage(target / (strFile + ".png"), *image, image->vecRgba))
        {
            std::fprintf(stderr, "Cannot write the image of texture %s\n", HexId(pRecord->uTextureId).c_str());
            return 1;
        }
        if (!image->vecNormals.empty() && !WriteImage(target / (strFile + "_normal.png"), *image, image->vecNormals))
        {
            return 1;
        }
        std::snprintf(szLine, sizeof(szLine), "%08X\t%ux%u\t%u\t", pRecord->uTextureId, image->uWidth, image->uHeight,
                      pRecord->uBitsPerTexel);
        strIndex += szLine;
        strIndex += strFile;
        strIndex += ".png\t";
        strIndex += strName.empty() ? "-" : strName.c_str();
        strIndex += '\n';
        ++result.uWritten;
        result.uNamed += strName.empty() ? 0 : 1;
    }
    if (!tools::WriteText(target / "index.txt", strIndex))
    {
        return 1;
    }
    std::printf("%zu images written to %s (%zu named, %zu by ID", result.uWritten, szWriteTo, result.uNamed,
                result.uWritten - result.uNamed);
    std::printf(result.uFailed > 0 ? ", %zu could not be decoded)\n" : ")\n", result.uFailed);
    return result.uFailed > 0 ? 1 : 0;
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
