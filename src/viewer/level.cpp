/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level.cpp
 * Purpose: Reading the blocks of a level and connecting them.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/level.hpp"

#include "core/log.hpp"
#include "formats/container.hpp"
#include "formats/material.hpp"
#include "formats/region.hpp"
#include "formats/value_table.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/text.hpp"
#include "toolkit/textures.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <string_view>
#include <variant>

namespace amber
{

namespace
{

using toolkit::FindBlock;
using toolkit::ToLower;

// Shown for models without a material.
constexpr SVector3 GREY = {128.0F / 255.0F, 128.0F / 255.0F, 128.0F / 255.0F};

// Part of the texture name of surfaces which, by our interpretation, only hide
// what lies behind them and are not drawn themselves.
constexpr std::string_view OCCLUDER_TEXTURE = "socclude";

// The placements of a level and what their properties say about each object.
struct SProperties
{
    std::vector<formats::SPlacement> vecPlacements;
    // Per placement: the properties say that it is not drawn.
    std::vector<bool> vecNotDrawn;
    // Values of the property "Diffuse" by the block ID of the object. They take
    // part in the names of the textures.
    std::unordered_map<std::uint32_t, std::vector<float>> diffuse;
    std::optional<SLevelFog> fog;
    std::optional<SLevelSky> sky;
    // Block ID of the first object of the class of the sky.
    std::optional<std::uint32_t> uSkyObjectId;
    // Name of the terrain file without ending, empty if the level names none.
    std::string strTerrainName;
};

// A property holding an integer or a float.
std::optional<float> FindNumber(const formats::SValueTable& table, std::uint32_t uSet, std::string_view strName)
{
    const formats::SValue* pValue = formats::FindMember(table, uSet, strName);
    if (pValue == nullptr)
    {
        return std::nullopt;
    }
    if (const auto* pFloat = std::get_if<float>(&pValue->content))
    {
        return *pFloat;
    }
    if (const auto* pInteger = std::get_if<std::int32_t>(&pValue->content))
    {
        return static_cast<float>(*pInteger);
    }
    return std::nullopt;
}

// Takes over fog and sky if the property set describes them. The first one of
// each wins, which is the one set at the start in the original levels.
void ReadAtmosphere(const formats::SValueTable& table, std::uint32_t uSet, SProperties& properties)
{
    const auto Number = [&](std::string_view strName) { return FindNumber(table, uSet, strName); };
    const auto half = Number("FogHalf");
    const auto red = Number("R");
    const auto green = Number("G");
    const auto blue = Number("B");
    if (!properties.fog && half && red && green && blue)
    {
        properties.fog = SLevelFog{{*red / 255.0F, *green / 255.0F, *blue / 255.0F}, *half};
    }

    const auto height = Number("Height");
    const auto scale = Number("Scale");
    const auto fogNear = Number("FogNear");
    const auto fogFar = Number("FogFar");
    if (!properties.sky && height && scale && fogNear && fogFar)
    {
        const SVector2 wind = {Number("WindSpeedX").value_or(0.0F), Number("WindSpeedY").value_or(0.0F)};
        properties.sky = SLevelSky{*height, *scale, *fogNear, *fogFar, wind};
    }
}

void ReadPropertyValues(const formats::SValueTable& table, SProperties& properties)
{
    for (std::size_t i = 0; i < properties.vecPlacements.size(); ++i)
    {
        const formats::SPlacement& placement = properties.vecPlacements[i];
        if (placement.uPropertySet == 0)
        {
            continue;
        }
        const formats::SValue* pVisible = formats::FindMember(table, placement.uPropertySet, "Visible");
        const bool* pValue = pVisible != nullptr ? std::get_if<bool>(&pVisible->content) : nullptr;
        // Our interpretation: besides invisible placements, triggers are not drawn.
        const formats::SValue* pClass = formats::FindMember(table, placement.uPropertySet, "Class");
        const std::string* pClassName = pClass != nullptr ? std::get_if<std::string>(&pClass->content) : nullptr;
        properties.vecNotDrawn[i] = (pValue != nullptr && !*pValue) ||
                                    (pClassName != nullptr && pClassName->find("Trigger") != std::string::npos);
        // The sky object only names the texture of the sky.
        if (pClassName != nullptr && *pClassName == "CSky")
        {
            properties.vecNotDrawn[i] = true;
            if (!properties.uSkyObjectId)
            {
                properties.uSkyObjectId = placement.uObjectId;
            }
        }
        ReadAtmosphere(table, placement.uPropertySet, properties);
        if (pClassName != nullptr && *pClassName == "TerrainPlacement")
        {
            const formats::SValue* pFile = formats::FindMember(table, placement.uPropertySet, "File");
            if (const auto* pText = pFile != nullptr ? std::get_if<std::string>(&pFile->content) : nullptr)
            {
                properties.strTerrainName = *pText;
            }
        }

        const formats::SValue* pDiffuse = formats::FindMember(table, placement.uPropertySet, "Diffuse");
        const float* pNumber = pDiffuse != nullptr ? std::get_if<float>(&pDiffuse->content) : nullptr;
        if (pNumber == nullptr)
        {
            continue;
        }
        std::vector<float>& vecValues = properties.diffuse[placement.uObjectId];
        if (std::find(vecValues.begin(), vecValues.end(), *pNumber) == vecValues.end())
        {
            vecValues.push_back(*pNumber);
        }
    }
}

// Fills properties as far as the blocks of the level can be read.
void ReadProperties(const formats::CContainer& container, SProperties& properties)
{
    for (const formats::SContainerEntry& entry : container.GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::REGION))
        {
            continue;
        }
        std::string strError;
        auto region = formats::ParseRegion(container.GetData(entry), strError);
        if (!region)
        {
            LogWarning("Cannot read the placements: {}", strError);
            break;
        }
        properties.vecPlacements = std::move(region->vecPlacements);
        properties.vecNotDrawn.assign(properties.vecPlacements.size(), false);

        const formats::SContainerEntry* pTable =
            FindBlock(container, region->uValueTableId, formats::EBlockType::VALUE_TABLE);
        if (pTable != nullptr)
        {
            const auto table = formats::ParseValueTable(container.GetData(*pTable), strError);
            if (table)
            {
                ReadPropertyValues(*table, properties);
            }
            else
            {
                LogWarning("Cannot read the value table: {}", strError);
            }
        }
        // A level has one region.
        break;
    }
}

// What lets a texture be found in another way if the combination of the names
// has none.
struct SSubstitutes
{
    // The bump maps used with each first name, by the first name in lower case.
    std::map<std::string, std::vector<std::string>> bumpMaps;
    // All values of the property "Diffuse" in the level.
    std::vector<float> vecDiffuse;
};

// For some names the files have no texture without bump map, but one with a bump
// map which the level uses on other objects. Our interpretation: that one is
// meant, see docs/formats/texture.md.
std::optional<std::uint32_t> FindWithBumpMap(const CLevelTextures& textures, const std::string& strFirst,
                                             const SSubstitutes& substitutes)
{
    const auto it = substitutes.bumpMaps.find(ToLower(strFirst));
    if (it == substitutes.bumpMaps.end())
    {
        return std::nullopt;
    }
    for (const std::string& strBumpMap : it->second)
    {
        if (const auto uId = textures.Find(strFirst, strBumpMap, substitutes.vecDiffuse))
        {
            return uId;
        }
    }
    return std::nullopt;
}

std::vector<SLevelSlot> ReadSlots(const formats::CContainer& container, std::uint32_t uMaterialId,
                                  const CLevelTextures& textures, const std::vector<float>& vecDiffuse,
                                  const SSubstitutes& substitutes)
{
    std::vector<SLevelSlot> vecSlots;
    const auto material = toolkit::ReadMaterial(container, uMaterialId);
    if (!material)
    {
        return vecSlots;
    }
    for (const formats::SMaterialSlot& slot : material->vecSlots)
    {
        const std::string* pFirst = container.FindName(slot.uTextureKeys[0]);
        const std::string* pThird = container.FindName(slot.uTextureKeys[2]);
        const SVector3 colour = {static_cast<float>(slot.uColour[0]) / 255.0F,
                                 static_cast<float>(slot.uColour[1]) / 255.0F,
                                 static_cast<float>(slot.uColour[2]) / 255.0F};
        const bool bNamesTexture = pFirst != nullptr && !pFirst->empty();
        std::optional<std::uint32_t> uTextureId;
        if (bNamesTexture)
        {
            const bool bHasBumpMap = pThird != nullptr && !pThird->empty();
            uTextureId = textures.Find(*pFirst, bHasBumpMap ? *pThird : std::string(), vecDiffuse);
            if (!uTextureId && !bHasBumpMap)
            {
                uTextureId = FindWithBumpMap(textures, *pFirst, substitutes);
            }
        }
        const bool bOccluder = bNamesTexture && ToLower(*pFirst).find(OCCLUDER_TEXTURE) != std::string::npos;
        vecSlots.push_back({colour, uTextureId, bNamesTexture, bOccluder});
    }
    return vecSlots;
}

// Returns nothing if the object has no geometry that can be shown.
std::optional<SLevelModel> ReadModel(const formats::CContainer& container, const formats::SContainerEntry& object,
                                     const CLevelTextures& textures, const SProperties& properties,
                                     const SSubstitutes& substitutes)
{
    const std::string* pName = container.FindName(object.uKey);
    const auto objectModel = pName != nullptr ? toolkit::ReadObjectModel(container, object) : std::nullopt;
    if (!objectModel)
    {
        return std::nullopt;
    }
    const std::optional<formats::SMapping>& mapping = objectModel->mapping;

    SLevelModel model{*pName, {}, {}, mapping.has_value()};
    if (objectModel->polygons)
    {
        model.mesh = BuildMesh(*objectModel->polygons);
    }
    else
    {
        model.mesh = BuildMesh(*objectModel->triangles, mapping ? &*mapping : nullptr);
    }
    if (model.mesh.vecVertices.empty())
    {
        return std::nullopt;
    }
    if (mapping)
    {
        const auto it = properties.diffuse.find(object.uId);
        model.vecSlots = ReadSlots(container, mapping->uMaterialId, textures,
                                   it != properties.diffuse.end() ? it->second : std::vector<float>(), substitutes);
        model.bOccluder = !model.vecSlots.empty() && std::all_of(model.vecSlots.begin(), model.vecSlots.end(),
                                                                 [](const SLevelSlot& slot) { return slot.bOccluder; });
    }
    return model;
}

// Returns nothing and logs the reason.
std::optional<formats::STerrain> LoadTerrain(const std::string& strLevelPath, const std::string& strName)
{
    const std::filesystem::path folder = toolkit::FolderOf(toolkit::PathFromUtf8(strLevelPath));
    const auto path = toolkit::FindFileIgnoringCase(folder, strName + ".wtd");
    const auto file = path ? toolkit::ReadWholeFile(*path) : std::nullopt;
    if (!file)
    {
        LogWarning("Cannot read the terrain '{}.wtd' in '{}'", strName, folder.string());
        return std::nullopt;
    }
    std::string strError;
    auto terrain = formats::ParseTerrain(*file, strError);
    if (!terrain)
    {
        LogWarning("Cannot load the terrain '{}': {}", strName, strError);
        return std::nullopt;
    }
    LogInfo("Terrain '{}': grid {}, {} divided nodes, {} cells", strName, terrain->uGridSize, terrain->vecNodes.size(),
            terrain->vecLeaves.size());
    return terrain;
}

} // namespace

std::optional<SLevel> LoadLevel(const std::string& strPath, CLevelTextures& textures)
{
    std::string strError;
    const auto container = toolkit::OpenLevel(toolkit::PathFromUtf8(strPath), strError);
    if (!container)
    {
        LogError("Cannot load '{}': {}", strPath, strError);
        return std::nullopt;
    }
    const std::vector<toolkit::STextureSlot> vecTextureSlots = toolkit::CollectTextureSlots(*container);
    textures.Identify(toolkit::PlainTextureNames(vecTextureSlots));
    const SSubstitutes substitutes = {toolkit::BumpMapsByFirstName(vecTextureSlots),
                                      toolkit::CollectDiffuseValues(*container)};
    SProperties properties;
    ReadProperties(*container, properties);

    SLevel level;
    // Block ID of an object to its position in the models.
    std::unordered_map<std::uint32_t, std::size_t> modelNumbers;
    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::OBJECT))
        {
            continue;
        }
        if (auto model = ReadModel(*container, entry, textures, properties, substitutes))
        {
            modelNumbers.emplace(entry.uId, level.vecModels.size());
            level.vecModels.push_back(std::move(*model));
        }
    }
    if (level.vecModels.empty())
    {
        LogError("'{}' contains no models", strPath);
        return std::nullopt;
    }

    for (std::size_t i = 0; i < properties.vecPlacements.size(); ++i)
    {
        const formats::SPlacement& placement = properties.vecPlacements[i];
        const auto it = modelNumbers.find(placement.uObjectId);
        if (it == modelNumbers.end())
        {
            continue;
        }
        const SLevelModel& model = level.vecModels[it->second];
        const bool bHidden = !model.bHasMapping || model.bOccluder || properties.vecNotDrawn[i];
        level.vecPlacements.push_back({it->second, placement.position, placement.rotation, placement.flScale, bHidden});
    }
    level.fog = properties.fog;
    level.sky = properties.sky;
    if (properties.uSkyObjectId)
    {
        const auto it = modelNumbers.find(*properties.uSkyObjectId);
        if (it != modelNumbers.end() && !level.vecModels[it->second].vecSlots.empty())
        {
            level.uSkyTextureId = level.vecModels[it->second].vecSlots.front().uTextureId;
        }
    }
    if (!properties.strTerrainName.empty())
    {
        level.terrain = LoadTerrain(strPath, properties.strTerrainName);
    }
    LogInfo("Level '{}': {} models, {} placements", strPath, level.vecModels.size(), level.vecPlacements.size());
    return level;
}

CLevelUploader::CLevelUploader(CSceneRenderer& renderer, const CLevelTextures& textures)
    : m_renderer(renderer), m_textures(textures)
{
}

std::size_t CLevelUploader::Add(const SLevelModel& model, bool bOverlay)
{
    std::vector<SSurface> vecSurfaces;
    for (const SMeshPart& part : model.mesh.vecParts)
    {
        SSurface surface = {GREY, NO_TEXTURE};
        if (part.uMaterialSlot < model.vecSlots.size())
        {
            const SLevelSlot& slot = model.vecSlots[part.uMaterialSlot];
            surface.colour = slot.colour;
            if (slot.uTextureId)
            {
                auto it = m_textureNumbers.find(*slot.uTextureId);
                if (it == m_textureNumbers.end())
                {
                    if (const auto image = m_textures.Decode(*slot.uTextureId))
                    {
                        it = m_textureNumbers.emplace(*slot.uTextureId, m_renderer.AddTexture(*image)).first;
                    }
                }
                if (it != m_textureNumbers.end())
                {
                    surface.uTexture = it->second;
                }
            }
            m_uMissing += slot.bNamesTexture && surface.uTexture == NO_TEXTURE ? 1 : 0;
        }
        vecSurfaces.push_back(surface);
    }
    return m_renderer.AddModel(model.mesh, vecSurfaces, bOverlay);
}

} // namespace amber
