/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_details.cpp
 * Purpose: The fields and references of an entry, see entry_details.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/entry_details.hpp"

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/material.hpp"
#include "formats/object.hpp"
#include "formats/region.hpp"
#include "formats/triangle_model.hpp"
#include "formats/value_table.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <utility>

namespace amber::toolkit
{

namespace
{

using formats::EBlockType;

// The names of the three textures of a material slot, in their order.
constexpr std::array<const char*, formats::TEXTURES_PER_SLOT> SLOT_TEXTURES = {"texture", "opacity", "bump map"};

bool HasType(const formats::SContainerEntry& entry, EBlockType eType)
{
    return entry.uType == static_cast<std::uint32_t>(eType);
}

std::string Hex(std::uint32_t uValue)
{
    return std::format("{:08X}", uValue);
}

std::string TypeName(std::uint32_t uType)
{
    const char* szType = formats::BlockTypeName(uType);
    return szType != nullptr ? szType : Hex(uType);
}

// "80000003 geometry" and the name, if the key has one.
std::string DescribeTarget(const formats::CContainer& container, const formats::SContainerEntry& entry)
{
    std::string strText = Hex(entry.uId) + " " + TypeName(entry.uType);
    if (const std::string* pName = container.FindName(entry.uKey); pName != nullptr && !pName->empty())
    {
        strText += " ";
        strText += *pName;
    }
    return strText;
}

// A field that refers to the block uId; 0 means none.
SEntryField Reference(const formats::CContainer& container, std::string strLabel, std::uint32_t uId)
{
    if (uId == 0)
    {
        return {std::move(strLabel), "none", std::nullopt};
    }
    if (const formats::SContainerEntry* pTarget = container.FindById(uId))
    {
        return {std::move(strLabel), DescribeTarget(container, *pTarget), uId};
    }
    return {std::move(strLabel), Hex(uId) + " (not in the file)", std::nullopt};
}

SEntryField Number(std::string strLabel, std::size_t uValue)
{
    return {std::move(strLabel), std::to_string(uValue), std::nullopt};
}

template <std::size_t COUNT> std::string HexWords(const std::array<std::uint32_t, COUNT>& words)
{
    std::string strText;
    for (const std::uint32_t uWord : words)
    {
        if (!strText.empty())
        {
            strText += ' ';
        }
        strText += Hex(uWord);
    }
    return strText;
}

// A colour channel of the file, which may be larger than a byte.
std::uint8_t ColourByte(std::uint32_t uChannel)
{
    return static_cast<std::uint8_t>(std::min<std::uint32_t>(uChannel, 255));
}

// The name of a texture key: the file name, "none" without a texture.
std::string TextureName(const formats::CContainer& container, std::uint32_t uKey)
{
    const std::string* pName = container.FindName(uKey);
    if (pName == nullptr)
    {
        return "key " + Hex(uKey) + " without name";
    }
    return pName->empty() ? "none" : *pName;
}

void DescribeObject(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                    std::string& strError)
{
    const auto object = formats::ParseObject(data, strError);
    if (!object)
    {
        return;
    }
    section.vecFields.push_back(Reference(container, "Geometry", object->uGeometryId));
    section.vecFields.push_back(Reference(container, "Mapping", object->uMappingId));
}

void DescribeGeometry(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                      std::string& strError)
{
    std::string strPolygonError;
    if (const auto geometry = formats::ParseGeometry(data, strPolygonError))
    {
        section.vecFields.push_back({"Kind", "polygon model", std::nullopt});
        section.vecFields.push_back(Reference(container, "Material", geometry->uMaterialId));
        section.vecFields.push_back(Number("Points", geometry->vecPoints.size()));
        section.vecFields.push_back(Number("Vertices", geometry->vecVertices.size()));
        section.vecFields.push_back(Number("Indices", geometry->vecIndices.size()));
        section.vecFields.push_back(Number("Faces", geometry->vecFaces.size()));
        section.vecFields.push_back(Number("Extra points", geometry->vecExtraPoints.size()));
        section.vecFields.push_back({"Unknown header", HexWords(geometry->uUnknownHeader), std::nullopt});
        return;
    }
    std::string strTriangleError;
    if (const auto model = formats::ParseTriangleModel(data, strTriangleError))
    {
        section.vecFields.push_back({"Kind", "triangle model", std::nullopt});
        section.vecFields.push_back(Number("Points", model->vecPoints.size()));
        section.vecFields.push_back(Number("Triangles", model->vecIndices.size() / 3));
        section.vecFields.push_back(Number("Face normals", model->vecFaceNormals.size()));
        section.vecFields.push_back(Number("Corner normals", model->vecCornerNormals.size()));
        section.vecFields.push_back(Number("Extra points", model->vecExtraPoints.size()));
        section.vecFields.push_back({"Unknown header", HexWords(model->uUnknownHeader), std::nullopt});
        return;
    }
    strError = "neither a polygon model (" + strPolygonError + ") nor a triangle model (" + strTriangleError + ")";
}

void DescribeMapping(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                     std::string& strError)
{
    const auto mapping = formats::ParseMapping(data, strError);
    if (!mapping)
    {
        return;
    }
    section.vecFields.push_back(Reference(container, "Material", mapping->uMaterialId));
    section.vecFields.push_back(Number("Texture coordinates", mapping->vecTextureCoordinates.size()));
    section.vecFields.push_back(Number("Triangles", mapping->vecMaterialSlots.size()));
}

// The texture a slot shows; nothing if it names none or it is not in the files.
std::optional<std::uint32_t> FindSlotTexture(const formats::CContainer& container, const formats::SMaterialSlot& slot,
                                             const CTextureFinder& finder)
{
    const std::string* pFirst = container.FindName(slot.uTextureKeys[0]);
    if (pFirst == nullptr || pFirst->empty())
    {
        return std::nullopt;
    }
    const std::string* pThird = container.FindName(slot.uTextureKeys[2]);
    return finder.FindInLevel(*pFirst, pThird != nullptr ? *pThird : std::string());
}

// The field of the first texture of a slot, with the texture ID if pTextures
// finds it.
SEntryField SlotTexture(const formats::CContainer& container, const formats::SMaterialSlot& slot, std::string strLabel,
                        const CTextureFinder* pTextures)
{
    SEntryField field{std::move(strLabel), TextureName(container, slot.uTextureKeys[0]), std::nullopt};
    const std::string* pFirst = container.FindName(slot.uTextureKeys[0]);
    if (pTextures == nullptr || pFirst == nullptr || pFirst->empty())
    {
        return field;
    }
    field.texture = FindSlotTexture(container, slot, *pTextures);
    if (!field.texture)
    {
        field.strValue += " (not in the texture files)";
    }
    return field;
}

void DescribeMaterial(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                      const CTextureFinder* pTextures, std::string& strError)
{
    const auto material = formats::ParseMaterial(data, strError);
    if (!material)
    {
        return;
    }
    section.vecFields.push_back(Number("Slots", material->vecSlots.size()));
    for (std::size_t uSlot = 0; uSlot < material->vecSlots.size(); ++uSlot)
    {
        const formats::SMaterialSlot& slot = material->vecSlots[uSlot];
        section.vecFields.push_back(
            SlotTexture(container, slot, std::format("Slot {} {}", uSlot, SLOT_TEXTURES[0]), pTextures));
        for (std::size_t uTexture = 1; uTexture < SLOT_TEXTURES.size(); ++uTexture)
        {
            section.vecFields.push_back({std::format("Slot {} {}", uSlot, SLOT_TEXTURES[uTexture]),
                                         TextureName(container, slot.uTextureKeys[uTexture]), std::nullopt});
        }
        SEntryField colour{std::format("Slot {} colour", uSlot),
                           std::format("{} {} {}", slot.uColour[0], slot.uColour[1], slot.uColour[2]), std::nullopt,
                           std::array<std::uint8_t, 3>{ColourByte(slot.uColour[0]), ColourByte(slot.uColour[1]),
                                                       ColourByte(slot.uColour[2])}};
        section.vecFields.push_back(std::move(colour));
    }
}

void DescribeRegion(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                    std::string& strError)
{
    const auto region = formats::ParseRegion(data, strError);
    if (!region)
    {
        return;
    }
    section.vecFields.push_back(Number("Placements", region->vecPlacements.size()));
    section.vecFields.push_back(Reference(container, "Value table", region->uValueTableId));
}

void DescribeValueTable(std::span<const std::uint8_t> data, SEntrySection& section, std::string& strError)
{
    const auto table = formats::ParseValueTable(data, strError);
    if (!table)
    {
        return;
    }
    section.vecFields.push_back(Number("Strings", table->vecStrings.size()));
    section.vecFields.push_back(Number("Values", table->vecValues.size()));
}

} // namespace

CReferenceIndex::CReferenceIndex(const formats::CContainer& container)
{
    const auto Add = [this](std::uint32_t uTarget, std::uint32_t uReferrer)
    {
        if (uTarget == 0)
        {
            return;
        }
        std::vector<std::uint32_t>& vecReferrers = m_referrers[uTarget];
        // A region names the same object for many placements.
        if (vecReferrers.empty() || vecReferrers.back() != uReferrer)
        {
            vecReferrers.push_back(uReferrer);
        }
    };

    std::string strError;
    for (const formats::SContainerEntry& entry : container.GetEntries())
    {
        const std::span<const std::uint8_t> data = container.GetData(entry);
        if (HasType(entry, EBlockType::OBJECT))
        {
            if (const auto object = formats::ParseObject(data, strError))
            {
                Add(object->uGeometryId, entry.uId);
                Add(object->uMappingId, entry.uId);
            }
        }
        else if (HasType(entry, EBlockType::MAPPING))
        {
            if (const auto mapping = formats::ParseMapping(data, strError))
            {
                Add(mapping->uMaterialId, entry.uId);
            }
        }
        else if (HasType(entry, EBlockType::GEOMETRY))
        {
            if (const auto geometry = formats::ParseGeometry(data, strError))
            {
                Add(geometry->uMaterialId, entry.uId);
            }
        }
        else if (HasType(entry, EBlockType::REGION))
        {
            if (const auto region = formats::ParseRegion(data, strError))
            {
                for (const formats::SPlacement& placement : region->vecPlacements)
                {
                    Add(placement.uObjectId, entry.uId);
                }
                Add(region->uValueTableId, entry.uId);
            }
        }
    }
}

CTextureUseIndex::CTextureUseIndex(const formats::CContainer& container, const CTextureFinder& finder)
{
    std::string strError;
    for (const formats::SContainerEntry& entry : container.GetEntries())
    {
        if (!HasType(entry, EBlockType::MATERIAL))
        {
            continue;
        }
        const auto material = formats::ParseMaterial(container.GetData(entry), strError);
        if (!material)
        {
            continue;
        }
        for (std::size_t uSlot = 0; uSlot < material->vecSlots.size(); ++uSlot)
        {
            if (const auto uTexture = FindSlotTexture(container, material->vecSlots[uSlot], finder))
            {
                m_uses[*uTexture].push_back({entry.uId, uSlot});
            }
        }
    }
}

std::span<const STextureUse> CTextureUseIndex::GetUses(std::uint32_t uTextureId) const
{
    const auto it = m_uses.find(uTextureId);
    if (it == m_uses.end())
    {
        return {};
    }
    return it->second;
}

SEntryDetails DescribeTexture(const formats::CContainer& container, const SLevelTextures& textures, std::size_t uIndex,
                              const CTextureUseIndex* pUses, const formats::SImage* pImage)
{
    SEntryDetails details;
    if (uIndex >= textures.list.vecTextures.size())
    {
        return details;
    }
    const SLevelTexture& texture = textures.list.vecTextures[uIndex];
    const formats::STextureRecord& record = *texture.pRecord;

    SEntrySection& section = details.vecSections.emplace_back();
    section.strTitle = "Texture";
    section.vecFields.push_back({"ID", Hex(record.uTextureId), std::nullopt});
    section.vecFields.push_back({"Name", texture.strName.empty() ? "(no name)" : texture.strName, std::nullopt});
    section.vecFields.push_back({"Export name", texture.strFileBase, std::nullopt});
    section.vecFields.push_back({"Size", std::format("{} x {}", record.uWidth, record.uHeight), std::nullopt});
    section.vecFields.push_back(Number("Bits per texel", record.uBitsPerTexel));
    section.vecFields.push_back(
        {"Palette", record.uPalette == formats::NO_PALETTE ? "none" : std::to_string(record.uPalette), std::nullopt});
    const auto uMipmaps =
        std::count_if(textures.files.directory.vecRecords.begin(), textures.files.directory.vecRecords.end(),
                      [&record](const formats::STextureRecord& other)
                      { return other.uTextureId == record.uTextureId && other.uMipSize != 0; });
    section.vecFields.push_back(Number("Mipmaps", static_cast<std::size_t>(uMipmaps)));
    if (pImage != nullptr)
    {
        section.vecFields.push_back({"Relief", pImage->vecNormals.empty() ? "no" : "yes", std::nullopt});
        const char* szTransparency = "none";
        if (pImage->bTransparent)
        {
            szTransparency = pImage->bBlended ? "blended" : "cut out";
        }
        section.vecFields.push_back({"Transparency", szTransparency, std::nullopt});
    }

    SEntrySection usedBy;
    usedBy.strTitle = "Used by";
    if (pUses != nullptr)
    {
        for (const STextureUse& use : pUses->GetUses(record.uTextureId))
        {
            SEntryField field = Reference(container, "material", use.uMaterialId);
            field.strValue += std::format(", slot {}", use.uSlot);
            usedBy.vecFields.push_back(std::move(field));
        }
    }
    if (!usedBy.vecFields.empty())
    {
        details.vecSections.push_back(std::move(usedBy));
    }
    return details;
}

std::span<const std::uint32_t> CReferenceIndex::GetReferrers(std::uint32_t uId) const
{
    const auto found = m_referrers.find(uId);
    if (found == m_referrers.end())
    {
        return {};
    }
    return found->second;
}

SEntryDetails DescribeEntry(const formats::CContainer& container, const formats::SContainerEntry& entry,
                            const CReferenceIndex& references, const CTextureFinder* pTextures)
{
    SEntryDetails details;

    SEntrySection& header = details.vecSections.emplace_back();
    header.strTitle = "Entry";
    header.vecFields.push_back({"ID", Hex(entry.uId), std::nullopt});
    header.vecFields.push_back({"Type", TypeName(entry.uType), std::nullopt});
    const std::string* pName = container.FindName(entry.uKey);
    header.vecFields.push_back({"Name", pName != nullptr ? *pName : "(no name)", std::nullopt});
    header.vecFields.push_back({"Key", Hex(entry.uKey), std::nullopt});
    header.vecFields.push_back(Number("Offset", entry.uOffset));
    header.vecFields.push_back(Number("Size", entry.uSize));

    SEntrySection content;
    content.strTitle = "Content";
    const std::span<const std::uint8_t> data = container.GetData(entry);
    if (HasType(entry, EBlockType::OBJECT))
    {
        DescribeObject(container, data, content, details.strError);
    }
    else if (HasType(entry, EBlockType::GEOMETRY))
    {
        DescribeGeometry(container, data, content, details.strError);
    }
    else if (HasType(entry, EBlockType::MAPPING))
    {
        DescribeMapping(container, data, content, details.strError);
    }
    else if (HasType(entry, EBlockType::MATERIAL))
    {
        DescribeMaterial(container, data, content, pTextures, details.strError);
    }
    else if (HasType(entry, EBlockType::REGION))
    {
        DescribeRegion(container, data, content, details.strError);
    }
    else if (HasType(entry, EBlockType::VALUE_TABLE))
    {
        DescribeValueTable(data, content, details.strError);
    }
    if (!content.vecFields.empty())
    {
        details.vecSections.push_back(std::move(content));
    }

    SEntrySection usedBy;
    usedBy.strTitle = "Used by";
    for (const std::uint32_t uReferrer : references.GetReferrers(entry.uId))
    {
        usedBy.vecFields.push_back(Reference(container, TypeName(container.FindById(uReferrer)->uType), uReferrer));
    }
    if (!usedBy.vecFields.empty())
    {
        details.vecSections.push_back(std::move(usedBy));
    }
    return details;
}

} // namespace amber::toolkit
