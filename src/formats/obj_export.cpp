/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    obj_export.cpp
 * Purpose: Text output of models in the OBJ and MTL formats.
 * Source:  General knowledge of the formats, see obj_export.hpp
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/obj_export.hpp"

#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/triangle_model.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace amber::formats
{

namespace
{

// Longest text of a float with the shortest form that reads back exactly.
constexpr std::size_t FLOAT_TEXT_SIZE = 32;

void AppendFloat(std::string& strOut, float flValue)
{
    char szText[FLOAT_TEXT_SIZE];
    const auto result = std::to_chars(szText, szText + sizeof(szText), flValue);
    strOut.append(szText, result.ptr);
}

void AppendNumber(std::string& strOut, std::uint32_t uValue)
{
    char szText[FLOAT_TEXT_SIZE];
    const auto result = std::to_chars(szText, szText + sizeof(szText), uValue);
    strOut.append(szText, result.ptr);
}

void AppendVector3(std::string& strOut, const char* szTag, const SVector3& value)
{
    strOut += szTag;
    strOut += ' ';
    AppendFloat(strOut, value.flX);
    strOut += ' ';
    AppendFloat(strOut, value.flY);
    strOut += ' ';
    AppendFloat(strOut, value.flZ);
    strOut += '\n';
}

void AppendVector2(std::string& strOut, const char* szTag, const SVector2& value)
{
    strOut += szTag;
    strOut += ' ';
    AppendFloat(strOut, value.flX);
    strOut += ' ';
    AppendFloat(strOut, value.flY);
    strOut += '\n';
}

// One corner of a face. Indices of OBJ start with 1. uTextureCoordinate is only
// used if bTextured is true.
void AppendCorner(std::string& strOut, std::uint32_t uPoint, bool bTextured, std::uint32_t uTextureCoordinate,
                  std::uint32_t uNormal)
{
    strOut += ' ';
    AppendNumber(strOut, uPoint + 1);
    strOut += '/';
    if (bTextured)
    {
        AppendNumber(strOut, uTextureCoordinate + 1);
    }
    strOut += '/';
    AppendNumber(strOut, uNormal + 1);
}

std::string SlotName(std::uint32_t uSlot)
{
    return "slot" + std::to_string(uSlot);
}

void AppendHeader(std::string& strOut, std::string_view strName, std::string_view strMaterialFile)
{
    strOut += "# ";
    strOut += strName;
    strOut += '\n';
    if (!strMaterialFile.empty())
    {
        strOut += "mtllib ";
        strOut += strMaterialFile;
        strOut += '\n';
    }
    strOut += "o ";
    strOut += strName;
    strOut += '\n';
}

void AppendMaterialUse(std::string& strOut, std::string_view strMaterialFile, std::uint32_t uSlot)
{
    if (!strMaterialFile.empty())
    {
        strOut += "usemtl " + SlotName(uSlot) + '\n';
    }
}

} // namespace

std::string BuildMtl(std::span<const SObjSlot> slots)
{
    std::string strOut;
    std::uint32_t uSlot = 0;
    for (const SObjSlot& slot : slots)
    {
        strOut += "newmtl " + SlotName(uSlot++) + '\n';
        if (slot.strTexture.empty())
        {
            strOut += "Kd";
            for (const float flChannel : slot.colour)
            {
                strOut += ' ';
                AppendFloat(strOut, flChannel);
            }
            strOut += '\n';
        }
        else
        {
            strOut += "Kd 1 1 1\nmap_Kd " + slot.strTexture + '\n';
        }
        strOut += '\n';
    }
    return strOut;
}

std::string BuildObj(const SGeometry& geometry, std::string_view strName, std::string_view strMaterialFile)
{
    std::string strOut;
    AppendHeader(strOut, strName, strMaterialFile);
    for (const SVector3& point : geometry.vecPoints)
    {
        AppendVector3(strOut, "v", point);
    }
    for (const SGeometryVertex& vertex : geometry.vecVertices)
    {
        AppendVector2(strOut, "vt", vertex.textureCoordinate);
    }
    for (const SGeometryVertex& vertex : geometry.vecVertices)
    {
        AppendVector3(strOut, "vn", vertex.normal);
    }

    // Faces of one slot together, in the order of the slots.
    std::map<std::uint32_t, std::vector<const SGeometryFace*>> slots;
    for (const SGeometryFace& face : geometry.vecFaces)
    {
        slots[face.uMaterialSlot].push_back(&face);
    }
    for (const auto& [uSlot, vecFaces] : slots)
    {
        AppendMaterialUse(strOut, strMaterialFile, uSlot);
        for (const SGeometryFace* pFace : vecFaces)
        {
            strOut += 'f';
            for (std::uint32_t uCorner = 0; uCorner < pFace->uCornerCount; ++uCorner)
            {
                // The parser has validated all references.
                const std::uint32_t uVertex = geometry.vecIndices[pFace->uFirstIndex + uCorner];
                AppendCorner(strOut, geometry.vecVertices[uVertex].uPoint, true, uVertex, uVertex);
            }
            strOut += '\n';
        }
    }
    return strOut;
}

std::string BuildObj(const STriangleModel& model, const SMapping* pMapping, std::string_view strName,
                     std::string_view strMaterialFile)
{
    const bool bMapped = pMapping != nullptr && pMapping->vecIndices.size() == model.vecIndices.size() &&
                         pMapping->vecMaterialSlots.size() == model.vecIndices.size() / 3;
    // A mapping without coordinates stores zero indices only.
    const bool bTextured = bMapped && !pMapping->vecTextureCoordinates.empty();

    std::string strOut;
    AppendHeader(strOut, strName, strMaterialFile);
    for (const SVector3& point : model.vecPoints)
    {
        AppendVector3(strOut, "v", point);
    }
    if (bTextured)
    {
        for (const SVector2& coordinate : pMapping->vecTextureCoordinates)
        {
            AppendVector2(strOut, "vt", coordinate);
        }
    }
    // One normal per corner. Where it has length 0 the normal of the face
    // replaces it.
    for (std::size_t i = 0; i < model.vecIndices.size(); ++i)
    {
        const SVector3& corner = model.vecCornerNormals[i];
        const bool bEmpty = corner.flX == 0.0F && corner.flY == 0.0F && corner.flZ == 0.0F;
        AppendVector3(strOut, "vn", bEmpty ? model.vecFaceNormals[i / 3] : corner);
    }

    std::map<std::uint32_t, std::vector<std::size_t>> slots;
    for (std::size_t uTriangle = 0; uTriangle < model.vecIndices.size() / 3; ++uTriangle)
    {
        slots[bMapped ? pMapping->vecMaterialSlots[uTriangle] : 0].push_back(uTriangle);
    }
    for (const auto& [uSlot, vecTriangles] : slots)
    {
        AppendMaterialUse(strOut, strMaterialFile, uSlot);
        for (const std::size_t uTriangle : vecTriangles)
        {
            strOut += 'f';
            for (std::size_t uCorner = uTriangle * 3; uCorner < uTriangle * 3 + 3; ++uCorner)
            {
                AppendCorner(strOut, model.vecIndices[uCorner], bTextured,
                             bTextured ? pMapping->vecIndices[uCorner] : 0, static_cast<std::uint32_t>(uCorner));
            }
            strOut += '\n';
        }
    }
    return strOut;
}

} // namespace amber::formats
