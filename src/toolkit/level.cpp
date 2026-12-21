/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level.cpp
 * Purpose: Opening level files and reading their objects, see level.hpp.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/level.hpp"

#include "formats/object.hpp"
#include "formats/szdd.hpp"
#include "formats/text.hpp"
#include "toolkit/files.hpp"

#include <system_error>
#include <unordered_set>
#include <utility>

namespace amber::toolkit
{

std::optional<std::filesystem::path> FindLevelFile(std::string_view strName, const std::filesystem::path& dataFolder)
{
    std::filesystem::path given = PathFromUtf8(strName);
    std::error_code error;
    if (std::filesystem::is_regular_file(given, error))
    {
        return given;
    }
    // An absolute path stays as it is.
    const std::filesystem::path folder = dataFolder / given.parent_path();
    const std::string strFile = PathToUtf8(given.filename());
    if (strFile.empty() || folder.empty())
    {
        return std::nullopt;
    }
    for (const std::string& strTried : {strFile, strFile + std::string(LEVEL_EXTENSION)})
    {
        const auto found = FindFileIgnoringCase(folder, strTried);
        if (found && std::filesystem::is_regular_file(*found, error))
        {
            return found;
        }
    }
    return std::nullopt;
}

std::vector<std::string> ListLevelNames(const std::filesystem::path& dataFolder)
{
    std::vector<std::string> vecNames;
    for (const std::filesystem::path& file : FindFilesWithExtension(dataFolder, LEVEL_EXTENSION))
    {
        vecNames.push_back(formats::ToLower(PathToUtf8(file.stem())));
    }
    return vecNames;
}

std::optional<std::vector<std::uint8_t>> ReadLevelData(const std::filesystem::path& path, std::string& strError,
                                                       bool* pbPacked, formats::CProgress* pProgress)
{
    auto data = ReadWholeFile(path, pProgress);
    if (!data)
    {
        strError = formats::IsCanceled(pProgress) ? std::string(formats::CANCELED) : "cannot be read";
        return std::nullopt;
    }
    const bool bPacked = formats::IsSzdd(*data);
    if (pbPacked != nullptr)
    {
        *pbPacked = bPacked;
    }
    if (bPacked)
    {
        formats::BeginPart(pProgress, "Unpacking " + PathToUtf8(path.filename()), 0, formats::EProgressUnit::BYTES);
        return formats::UnpackSzdd(*data, strError, pProgress);
    }
    return data;
}

std::optional<formats::CContainer> OpenLevel(const std::filesystem::path& path, std::string& strError,
                                             formats::CProgress* pProgress)
{
    auto data = ReadLevelData(path, strError, nullptr, pProgress);
    if (!data)
    {
        return std::nullopt;
    }
    formats::BeginPart(pProgress, "Parsing the blocks of " + PathToUtf8(path.filename()), 0);
    return formats::CContainer::Parse(std::move(*data), strError);
}

const formats::SContainerEntry* FindBlock(const formats::CContainer& container, std::uint32_t uId,
                                          formats::EBlockType type)
{
    const formats::SContainerEntry* pEntry = container.FindById(uId);
    return pEntry != nullptr && pEntry->uType == static_cast<std::uint32_t>(type) ? pEntry : nullptr;
}

const formats::SContainerEntry* FindRegion(const formats::CContainer& level)
{
    for (const formats::SContainerEntry& entry : level.GetEntries())
    {
        if (entry.uType == static_cast<std::uint32_t>(formats::EBlockType::REGION))
        {
            return &entry;
        }
    }
    return nullptr;
}

std::optional<SObjectModel> ReadObjectModel(const formats::CContainer& container,
                                            const formats::SContainerEntry& object)
{
    std::string strError;
    const auto block = formats::ParseObject(container.GetData(object), strError);
    if (!block)
    {
        return std::nullopt;
    }
    const formats::SContainerEntry* pGeometry = FindBlock(container, block->uGeometryId, formats::EBlockType::GEOMETRY);
    if (pGeometry == nullptr)
    {
        return std::nullopt;
    }

    SObjectModel model;
    if (const formats::SContainerEntry* pMapping =
            FindBlock(container, block->uMappingId, formats::EBlockType::MAPPING))
    {
        model.mapping = formats::ParseMapping(container.GetData(*pMapping), strError);
    }
    const std::span<const std::uint8_t> data = container.GetData(*pGeometry);
    model.polygons = formats::ParseGeometry(data, strError);
    if (!model.polygons)
    {
        model.triangles = formats::ParseTriangleModel(data, strError);
        if (!model.triangles)
        {
            return std::nullopt;
        }
    }
    return model;
}

const formats::SContainerEntry* FindModelObject(const formats::CContainer& container,
                                                const formats::SContainerEntry& entry)
{
    const auto IsType = [](const formats::SContainerEntry& candidate, formats::EBlockType eType)
    { return candidate.uType == static_cast<std::uint32_t>(eType); };
    if (IsType(entry, formats::EBlockType::OBJECT))
    {
        return &entry;
    }
    // The blocks only refer downwards: object to geometry and mapping, mapping
    // to material. So the way up is a search.
    std::unordered_set<std::uint32_t> mappingIds;
    std::string strError;
    if (IsType(entry, formats::EBlockType::MAPPING))
    {
        mappingIds.insert(entry.uId);
    }
    else if (IsType(entry, formats::EBlockType::MATERIAL))
    {
        for (const formats::SContainerEntry& candidate : container.GetEntries())
        {
            if (!IsType(candidate, formats::EBlockType::MAPPING))
            {
                continue;
            }
            const auto mapping = formats::ParseMapping(container.GetData(candidate), strError);
            if (mapping && mapping->uMaterialId == entry.uId)
            {
                mappingIds.insert(candidate.uId);
            }
        }
    }
    else if (!IsType(entry, formats::EBlockType::GEOMETRY))
    {
        return nullptr;
    }

    for (const formats::SContainerEntry& candidate : container.GetEntries())
    {
        if (!IsType(candidate, formats::EBlockType::OBJECT))
        {
            continue;
        }
        const auto block = formats::ParseObject(container.GetData(candidate), strError);
        if (block && (block->uGeometryId == entry.uId || mappingIds.contains(block->uMappingId)))
        {
            return &candidate;
        }
    }
    return nullptr;
}

std::optional<formats::SMaterial> ReadMaterial(const formats::CContainer& container, std::uint32_t uMaterialId)
{
    const formats::SContainerEntry* pEntry = FindBlock(container, uMaterialId, formats::EBlockType::MATERIAL);
    if (pEntry == nullptr)
    {
        return std::nullopt;
    }
    std::string strError;
    return formats::ParseMaterial(container.GetData(*pEntry), strError);
}

} // namespace amber::toolkit
