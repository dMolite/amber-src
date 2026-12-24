/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_details.cpp
 * Purpose: The fields, tables and references of an entry, see
 *          entry_details.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/entry_details.hpp"

#include "toolkit/entry_fields.hpp"
#include "toolkit/scene_details.hpp"

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/material.hpp"
#include "formats/object.hpp"
#include "formats/region.hpp"
#include "formats/text.hpp"
#include "formats/triangle_model.hpp"
#include "formats/value_table.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <utility>

namespace amber::toolkit
{

namespace
{

using formats::EBlockType;

// The names of the three textures of a material slot, in their order.
constexpr std::array<const char*, formats::TEXTURES_PER_SLOT> SLOT_TEXTURES = {"texture", "opacity", "bump map"};

using fields::AddCells;
using fields::AddTable;
using fields::Float;
using fields::Hex;
using fields::HexWords;
using fields::Number;
using fields::Reference;
using fields::TypeName;

bool HasType(const formats::SContainerEntry& entry, EBlockType eType)
{
    return entry.uType == static_cast<std::uint32_t>(eType);
}

// A list of positions: number, x, y, z.
void AddPointTable(std::vector<SEntryTable>& vecTables, std::string strTitle, const std::vector<SVector3>& vecPoints)
{
    SEntryTable* pTable = AddTable(vecTables, std::move(strTitle), {"#", "X", "Y", "Z"}, vecPoints.size());
    if (pTable == nullptr)
    {
        return;
    }
    for (std::size_t uPoint = 0; uPoint < vecPoints.size(); ++uPoint)
    {
        pTable->vecCells.push_back(std::to_string(uPoint));
        AddCells(pTable->vecCells, vecPoints[uPoint]);
    }
}

// A color channel of the file, which may be larger than a byte.
std::uint8_t ColorByte(std::uint32_t uChannel)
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

// Vertices: the point, normal and texture coordinate of each corner. Faces:
// their corners as positions in the vertices, plane and material slot.
void AddPolygonTables(const formats::SGeometry& geometry, std::vector<SEntryTable>& vecTables)
{
    AddPointTable(vecTables, "Points", geometry.vecPoints);

    if (SEntryTable* pVertices =
            AddTable(vecTables, "Vertices", {"#", "Point", "Normal X", "Normal Y", "Normal Z", "U", "V", "Unknown 24"},
                     geometry.vecVertices.size()))
    {
        for (std::size_t uVertex = 0; uVertex < geometry.vecVertices.size(); ++uVertex)
        {
            const formats::SGeometryVertex& vertex = geometry.vecVertices[uVertex];
            pVertices->vecCells.push_back(std::to_string(uVertex));
            pVertices->vecCells.push_back(std::to_string(vertex.uPoint));
            AddCells(pVertices->vecCells, vertex.normal);
            pVertices->vecCells.push_back(Float(vertex.textureCoordinate.flX));
            pVertices->vecCells.push_back(Float(vertex.textureCoordinate.flY));
            pVertices->vecCells.push_back(HexWords(vertex.uUnknown24));
        }
    }

    // Not every index belongs to a face, so they have a table of their own.
    if (SEntryTable* pIndices = AddTable(vecTables, "Indices", {"#", "Vertex"}, geometry.vecIndices.size()))
    {
        for (std::size_t uIndex = 0; uIndex < geometry.vecIndices.size(); ++uIndex)
        {
            pIndices->vecCells.push_back(std::to_string(uIndex));
            pIndices->vecCells.push_back(std::to_string(geometry.vecIndices[uIndex]));
        }
    }

    if (SEntryTable* pFaces = AddTable(
            vecTables, "Faces",
            {"#", "Corners", "First index", "Vertices", "Normal X", "Normal Y", "Normal Z", "Distance", "Slot"},
            geometry.vecFaces.size()))
    {
        for (std::size_t uFace = 0; uFace < geometry.vecFaces.size(); ++uFace)
        {
            const formats::SGeometryFace& face = geometry.vecFaces[uFace];
            // The parser has checked that the indices are there.
            std::string strVertices;
            for (std::uint32_t uCorner = 0; uCorner < face.uCornerCount; ++uCorner)
            {
                if (!strVertices.empty())
                {
                    strVertices += ' ';
                }
                strVertices += std::to_string(geometry.vecIndices[face.uFirstIndex + uCorner]);
            }
            pFaces->vecCells.push_back(std::to_string(uFace));
            pFaces->vecCells.push_back(std::to_string(face.uCornerCount));
            pFaces->vecCells.push_back(std::to_string(face.uFirstIndex));
            pFaces->vecCells.push_back(std::move(strVertices));
            AddCells(pFaces->vecCells, face.normal);
            pFaces->vecCells.push_back(Float(face.flPlaneDistance));
            pFaces->vecCells.push_back(std::to_string(face.uMaterialSlot));
        }
    }

    AddPointTable(vecTables, "Extra points", geometry.vecExtraPoints);
}

// Triangles: their three points and face normal. Corner normals: one per
// corner of every triangle.
void AddTriangleTables(const formats::STriangleModel& model, std::vector<SEntryTable>& vecTables)
{
    AddPointTable(vecTables, "Points", model.vecPoints);

    const std::size_t uTriangles = model.vecIndices.size() / 3;
    if (SEntryTable* pTriangles =
            AddTable(vecTables, "Triangles", {"#", "Point 1", "Point 2", "Point 3", "Normal X", "Normal Y", "Normal Z"},
                     uTriangles))
    {
        for (std::size_t uTriangle = 0; uTriangle < uTriangles; ++uTriangle)
        {
            pTriangles->vecCells.push_back(std::to_string(uTriangle));
            for (std::size_t uCorner = 0; uCorner < 3; ++uCorner)
            {
                pTriangles->vecCells.push_back(std::to_string(model.vecIndices[(uTriangle * 3) + uCorner]));
            }
            if (uTriangle < model.vecFaceNormals.size())
            {
                AddCells(pTriangles->vecCells, model.vecFaceNormals[uTriangle]);
            }
            else
            {
                pTriangles->vecCells.insert(pTriangles->vecCells.end(), 3, std::string());
            }
        }
    }

    if (SEntryTable* pCorners = AddTable(vecTables, "Corner normals", {"#", "Triangle", "Point", "X", "Y", "Z"},
                                         model.vecCornerNormals.size()))
    {
        for (std::size_t uCorner = 0; uCorner < model.vecCornerNormals.size(); ++uCorner)
        {
            pCorners->vecCells.push_back(std::to_string(uCorner));
            pCorners->vecCells.push_back(std::to_string(uCorner / 3));
            pCorners->vecCells.push_back(uCorner < model.vecIndices.size() ? std::to_string(model.vecIndices[uCorner])
                                                                           : std::string());
            AddCells(pCorners->vecCells, model.vecCornerNormals[uCorner]);
        }
    }

    AddPointTable(vecTables, "Extra points", model.vecExtraPoints);
}

void DescribeGeometry(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                      std::vector<SEntryTable>& vecTables, std::string& strError)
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
        AddPolygonTables(*geometry, vecTables);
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
        AddTriangleTables(*model, vecTables);
        return;
    }
    strError = "neither a polygon model (" + strPolygonError + ") nor a triangle model (" + strTriangleError + ")";
}

void DescribeMapping(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                     std::vector<SEntryTable>& vecTables, std::string& strError)
{
    const auto mapping = formats::ParseMapping(data, strError);
    if (!mapping)
    {
        return;
    }
    section.vecFields.push_back(Reference(container, "Material", mapping->uMaterialId));
    section.vecFields.push_back(Number("Texture coordinates", mapping->vecTextureCoordinates.size()));
    section.vecFields.push_back(Number("Triangles", mapping->vecMaterialSlots.size()));

    if (SEntryTable* pCoordinates =
            AddTable(vecTables, "Texture coordinates", {"#", "U", "V"}, mapping->vecTextureCoordinates.size()))
    {
        for (std::size_t uCoordinate = 0; uCoordinate < mapping->vecTextureCoordinates.size(); ++uCoordinate)
        {
            pCoordinates->vecCells.push_back(std::to_string(uCoordinate));
            pCoordinates->vecCells.push_back(Float(mapping->vecTextureCoordinates[uCoordinate].flX));
            pCoordinates->vecCells.push_back(Float(mapping->vecTextureCoordinates[uCoordinate].flY));
        }
    }

    // The corners as positions in the texture coordinates, and the slot of the
    // material; the triangles are those of the triangle model.
    const std::size_t uTriangles = mapping->vecMaterialSlots.size();
    if (SEntryTable* pTriangles =
            AddTable(vecTables, "Triangles", {"#", "Coordinate 1", "Coordinate 2", "Coordinate 3", "Slot"}, uTriangles))
    {
        for (std::size_t uTriangle = 0; uTriangle < uTriangles; ++uTriangle)
        {
            pTriangles->vecCells.push_back(std::to_string(uTriangle));
            for (std::size_t uCorner = 0; uCorner < 3; ++uCorner)
            {
                pTriangles->vecCells.push_back(std::to_string(mapping->vecIndices[(uTriangle * 3) + uCorner]));
            }
            pTriangles->vecCells.push_back(std::to_string(mapping->vecMaterialSlots[uTriangle]));
        }
    }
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
        SEntryField color{std::format("Slot {} color", uSlot),
                          std::format("{} {} {}", slot.uColor[0], slot.uColor[1], slot.uColor[2]), std::nullopt,
                          std::array<std::uint8_t, 3>{ColorByte(slot.uColor[0]), ColorByte(slot.uColor[1]),
                                                      ColorByte(slot.uColor[2])}};
        section.vecFields.push_back(std::move(color));
    }
}

void DescribeRegion(const formats::CContainer& container, std::span<const std::uint8_t> data, SEntrySection& section,
                    std::vector<SEntryTable>& vecTables, std::string& strError)
{
    const auto region = formats::ParseRegion(data, strError);
    if (!region)
    {
        return;
    }
    section.vecFields.push_back(Number("Placements", region->vecPlacements.size()));
    section.vecFields.push_back(Reference(container, "Value table", region->uValueTableId));

    SEntryTable* pPlacements = AddTable(
        vecTables, "Placements",
        {"#", "Name", "Object", "X", "Y", "Z", "Rotation X", "Rotation Y", "Rotation Z", "Scale", "Property set"},
        region->vecPlacements.size());
    if (pPlacements == nullptr)
    {
        return;
    }
    // The object column links to the object block.
    pPlacements->linkColumn = 2;
    pPlacements->vecTargets.reserve(region->vecPlacements.size());
    for (std::size_t uPlacement = 0; uPlacement < region->vecPlacements.size(); ++uPlacement)
    {
        const formats::SPlacement& placement = region->vecPlacements[uPlacement];
        pPlacements->vecCells.push_back(std::to_string(uPlacement));
        const std::string* pName = container.FindName(placement.uNameKey);
        pPlacements->vecCells.push_back(pName != nullptr ? *pName : "key " + Hex(placement.uNameKey) + " without name");

        std::string strObject = Hex(placement.uObjectId);
        std::optional<std::uint32_t> target;
        if (const formats::SContainerEntry* pObject = container.FindById(placement.uObjectId))
        {
            target = placement.uObjectId;
            if (const std::string* pObjectName = container.FindName(pObject->uKey);
                pObjectName != nullptr && !pObjectName->empty())
            {
                strObject += " " + *pObjectName;
            }
        }
        else
        {
            strObject += " (not in the file)";
        }
        pPlacements->vecCells.push_back(std::move(strObject));
        pPlacements->vecTargets.push_back(target);

        AddCells(pPlacements->vecCells, placement.position);
        AddCells(pPlacements->vecCells, placement.rotation);
        pPlacements->vecCells.push_back(Float(placement.flScale));
        pPlacements->vecCells.push_back(placement.uPropertySet == 0 ? "none" : std::to_string(placement.uPropertySet));
    }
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

std::size_t SEntryTable::GetRowCount() const
{
    return vecColumns.empty() ? 0 : vecCells.size() / vecColumns.size();
}

const std::string& SEntryTable::GetCell(std::size_t uRow, std::size_t uColumn) const
{
    return vecCells[(uRow * vecColumns.size()) + uColumn];
}

std::string TableToText(const SEntryTable& table)
{
    std::string strText;
    const auto AddLine = [&strText](const auto& begin, const auto& end)
    {
        for (auto it = begin; it != end; ++it)
        {
            if (it != begin)
            {
                strText += '\t';
            }
            strText += *it;
        }
        strText += '\n';
    };
    AddLine(table.vecColumns.begin(), table.vecColumns.end());
    const std::size_t uColumns = table.vecColumns.size();
    for (std::size_t uRow = 0; uRow < table.GetRowCount(); ++uRow)
    {
        const auto first = table.vecCells.begin() + static_cast<std::ptrdiff_t>(uRow * uColumns);
        AddLine(first, first + static_cast<std::ptrdiff_t>(uColumns));
    }
    return strText;
}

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
                            const CReferenceIndex& references, const CTextureFinder* pTextures,
                            const SSceneIndex* pScene)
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
    if (pScene != nullptr)
    {
        DescribeSceneBlock(container, entry, *pScene, content, details.vecTables, details.strError);
    }
    else if (HasType(entry, EBlockType::OBJECT))
    {
        DescribeObject(container, data, content, details.strError);
    }
    else if (HasType(entry, EBlockType::GEOMETRY))
    {
        DescribeGeometry(container, data, content, details.vecTables, details.strError);
    }
    else if (HasType(entry, EBlockType::MAPPING))
    {
        DescribeMapping(container, data, content, details.vecTables, details.strError);
    }
    else if (HasType(entry, EBlockType::MATERIAL))
    {
        DescribeMaterial(container, data, content, pTextures, details.strError);
    }
    else if (HasType(entry, EBlockType::REGION))
    {
        DescribeRegion(container, data, content, details.vecTables, details.strError);
    }
    else if (HasType(entry, EBlockType::VALUE_TABLE))
    {
        DescribeValueTable(data, content, details.strError);
    }
    // Each table belongs to the field that counts its rows.
    for (SEntryField& field : content.vecFields)
    {
        for (std::size_t uTable = 0; uTable < details.vecTables.size(); ++uTable)
        {
            if (details.vecTables[uTable].strTitle == field.strLabel)
            {
                field.table = uTable;
            }
        }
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

SEntryDetails DescribeSound(const CSoundCollection& sounds, const SSoundPlace& place, const SSoundNames* pNames)
{
    SEntryDetails details;
    if (!sounds.Contains(place))
    {
        return details;
    }
    const SAudioFile& audio = sounds.GetArchive(place);
    const formats::SAudioEntry& entry = audio.archive.vecEntries[place.uIndex];
    const SNamedId* pNamed = nullptr;
    if (pNames != nullptr)
    {
        if (const auto it = pNames->sounds.find(entry.uSoundId); it != pNames->sounds.end())
        {
            pNamed = &it->second;
        }
    }

    SEntrySection& section = details.vecSections.emplace_back();
    section.strTitle = "Sound";
    section.vecFields.push_back({"ID", Hex(entry.uSoundId), std::nullopt});
    section.vecFields.push_back({"Name", pNamed != nullptr ? pNamed->strName : "(no name)", std::nullopt});
    section.vecFields.push_back({"Archive", GetArchiveName(audio), std::nullopt});
    section.vecFields.push_back(Number("Position", place.uIndex));
    section.vecFields.push_back({"Offset", Hex(entry.uOffset), std::nullopt});
    section.vecFields.push_back(Number("Block size", entry.uLength));
    section.vecFields.push_back({"First value", Float(entry.flFirstValue), std::nullopt});
    section.vecFields.push_back({"Second value", Float(entry.flSecondValue), std::nullopt});

    const std::optional<formats::SSoundBlock>& sound = sounds.GetSound(place);
    if (sound)
    {
        section.vecFields.push_back({"Format", DescribeSoundFormat(*sound), std::nullopt});
        section.vecFields.push_back({"Length", std::format("{:.2f} s", formats::GetSeconds(*sound)), std::nullopt});
        section.vecFields.push_back(Number("Samples", formats::GetFrameCount(*sound)));
        section.vecFields.push_back(Number("Stored size", sound->uDataSize));
        section.vecFields.push_back(Number("Unpacked size", sound->uUnpackedSize));
    }
    else
    {
        details.strError = audio.vecSoundErrors[place.uIndex];
    }

    SEntrySection sameId;
    sameId.strTitle = "Same ID";
    for (const SSoundPlace& other : sounds.Find(entry.uSoundId))
    {
        if (other == place)
        {
            continue;
        }
        const std::optional<formats::SSoundBlock>& otherSound = sounds.GetSound(other);
        const std::string strSound =
            otherSound ? std::format("{:.2f} s, {}", formats::GetSeconds(*otherSound), DescribeSoundFormat(*otherSound))
                       : "damaged";
        sameId.vecFields.push_back({GetArchiveName(sounds.GetArchive(other)),
                                    std::format("position {}, {}", other.uIndex, strSound), std::nullopt});
    }
    if (!sameId.vecFields.empty())
    {
        details.vecSections.push_back(std::move(sameId));
    }

    if (sound && !sound->vecLines.empty())
    {
        SEntrySection& subtitles = details.vecSections.emplace_back();
        subtitles.strTitle = "Subtitles";
        for (std::size_t uLine = 0; uLine < sound->vecLines.size(); ++uLine)
        {
            const formats::SSubtitleLine& line = sound->vecLines[uLine];
            SEntryField field{std::format("Line {}", uLine + 1), formats::Windows1252ToUtf8(line.strText),
                              std::nullopt};
            field.subtitleLine = uLine;
            subtitles.vecFields.push_back(std::move(field));
        }
        std::string strDurations;
        for (const formats::SSubtitleLine& line : sound->vecLines)
        {
            strDurations += strDurations.empty() ? "" : ", ";
            strDurations += std::to_string(line.uDuration);
        }
        subtitles.vecFields.push_back({"Durations", std::move(strDurations), std::nullopt});
    }

    if (pNamed != nullptr && !pNamed->vecUses.empty())
    {
        SEntrySection& usedBy = details.vecSections.emplace_back();
        usedBy.strTitle = "Used by";
        for (const SNameUse& use : pNamed->vecUses)
        {
            usedBy.vecFields.push_back({use.strLevel, use.strProperty, std::nullopt});
        }
    }

    // The records of the material table that play the sound in one of their slots.
    const auto MaterialName = [pNames](std::uint32_t uMaterial)
    {
        if (pNames != nullptr)
        {
            if (const auto it = pNames->materials.find(uMaterial); it != pNames->materials.end())
            {
                return it->second;
            }
        }
        return Hex(uMaterial);
    };
    std::vector<std::string> vecCells;
    std::size_t uPlays = 0;
    for (const SAudioFile& archive : sounds.GetArchives())
    {
        for (const formats::SSoundMaterialRecord& record : archive.vecMaterials)
        {
            for (std::size_t uSlot = 0; uSlot < record.slots.size(); ++uSlot)
            {
                if (record.slots[uSlot].bUsed && record.slots[uSlot].uSoundId == entry.uSoundId)
                {
                    ++uPlays;
                    vecCells.push_back(MaterialName(record.uFirstMaterial));
                    vecCells.push_back(MaterialName(record.uSecondMaterial));
                    vecCells.push_back(std::to_string(uSlot));
                }
            }
        }
    }
    if (SEntryTable* pTable =
            AddTable(details.vecTables, "Material pairs", {"First material", "Second material", "Slot"}, uPlays))
    {
        pTable->vecCells = std::move(vecCells);
        SEntrySection& materials = details.vecSections.emplace_back();
        materials.strTitle = "Sound materials";
        SEntryField field = Number("Material pairs", uPlays);
        field.table = details.vecTables.size() - 1;
        materials.vecFields.push_back(std::move(field));
    }
    return details;
}

} // namespace amber::toolkit
