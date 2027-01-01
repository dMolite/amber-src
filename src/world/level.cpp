/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level.cpp
 * Purpose: Reading the blocks of a level and connecting them.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "world/level.hpp"

#include "core/log.hpp"
#include "formats/container.hpp"
#include "formats/material.hpp"
#include "formats/region.hpp"
#include "formats/text.hpp"
#include "formats/value_table.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "toolkit/textures.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <string_view>
#include <unordered_map>
#include <variant>

namespace amber
{

namespace
{

using formats::ToLower;
using toolkit::FindBlock;

// Part of the texture name of surfaces which, by our interpretation, only hide
// what lies behind them and are not drawn themselves.
constexpr std::string_view OCCLUDER_TEXTURE = "socclude";

// For objects whose placements have no value of "Diffuse".
const std::vector<float> NO_DIFFUSE;

// What the properties of the placements of a level say about each object.
struct SProperties
{
    // Per placement: the properties say that it is not drawn.
    std::vector<bool> vecNotDrawn;
    // Per placement: its class is one of the triggers.
    std::vector<bool> vecTrigger;
    // Per placement: the shape in which a location trigger reacts.
    std::vector<std::optional<toolkit::ETriggerVolume>> vecVolumes;
    // Per placement: a location trigger that reacts to the whole body.
    std::vector<bool> vecWholeBody;
    // Per placement: its class is CTerrainObj.
    std::vector<bool> vecTerrainObject;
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

void ReadPropertyValues(const formats::SValueTable& table, const std::vector<formats::SPlacement>& vecPlacements,
                        SProperties& properties)
{
    for (std::size_t i = 0; i < vecPlacements.size(); ++i)
    {
        const formats::SPlacement& placement = vecPlacements[i];
        if (placement.uPropertySet == 0)
        {
            continue;
        }
        const bool* pValue = formats::FindMemberAs<bool>(table, placement.uPropertySet, "Visible");
        // Our interpretation: besides invisible placements, triggers are not drawn.
        const std::string* pClassName = formats::FindMemberAs<std::string>(table, placement.uPropertySet, "Class");
        properties.vecTrigger[i] = pClassName != nullptr && toolkit::IsTriggerClass(*pClassName);
        if (pClassName != nullptr)
        {
            properties.vecVolumes[i] = toolkit::ReadTriggerVolume(table, placement.uPropertySet, *pClassName);
        }
        properties.vecWholeBody[i] =
            properties.vecVolumes[i] && toolkit::ReactsToWholeBody(table, placement.uPropertySet);
        properties.vecNotDrawn[i] = (pValue != nullptr && !*pValue) || properties.vecTrigger[i];
        properties.vecTerrainObject[i] = pClassName != nullptr && *pClassName == "CTerrainObj";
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
            if (const auto* pText = formats::FindMemberAs<std::string>(table, placement.uPropertySet, "File"))
            {
                properties.strTerrainName = *pText;
            }
        }

        const float* pNumber = formats::FindMemberAs<float>(table, placement.uPropertySet, "Diffuse");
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

// The placements of a level and its value table.
struct SLevelBlocks
{
    std::vector<formats::SPlacement> vecPlacements;
    // Nothing if it cannot be read.
    std::optional<formats::SValueTable> table;
};

// Without a readable value table the placements of the region alone, if it
// can be read. Logs what cannot be read.
SLevelBlocks ReadLevelBlocks(const formats::CContainer& container)
{
    SLevelBlocks blocks;
    std::string strError;
    if (auto regionWithTable = toolkit::ReadRegionWithTable(container, strError))
    {
        blocks.vecPlacements = std::move(regionWithTable->region.vecPlacements);
        blocks.table = std::move(regionWithTable->table);
        return blocks;
    }
    LogWarning("Cannot read the placements with their properties: {}", strError);
    const formats::SContainerEntry* pRegion = toolkit::FindRegion(container);
    if (pRegion == nullptr)
    {
        return blocks;
    }
    if (auto region = formats::ParseRegion(container.GetData(*pRegion), strError))
    {
        LogWarning("Showing the placements without their properties");
        blocks.vecPlacements = std::move(region->vecPlacements);
    }
    return blocks;
}

// pDiffuse holds the values of "Diffuse" of the placements of the object; with
// nullptr every value in the level is tried.
std::vector<SLevelSlot> ReadSlots(const formats::CContainer& container, std::uint32_t uMaterialId,
                                  const toolkit::SLevelTextures* pTextures, const std::vector<float>* pDiffuse)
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
        const SVector3 color = {static_cast<float>(slot.uColor[0]) / 255.0F,
                                static_cast<float>(slot.uColor[1]) / 255.0F,
                                static_cast<float>(slot.uColor[2]) / 255.0F};
        const bool bNamesTexture = pFirst != nullptr && !pFirst->empty();
        std::optional<std::uint32_t> uTextureId;
        if (bNamesTexture && pTextures != nullptr && pTextures->finder)
        {
            const std::string strThird = pThird != nullptr ? *pThird : std::string();
            uTextureId = pDiffuse != nullptr ? pTextures->finder->Find(*pFirst, strThird, *pDiffuse)
                                             : pTextures->finder->FindInLevel(*pFirst, strThird);
        }
        const bool bOccluder = bNamesTexture && ToLower(*pFirst).find(OCCLUDER_TEXTURE) != std::string::npos;
        vecSlots.push_back({color, uTextureId, bNamesTexture, bOccluder});
    }
    return vecSlots;
}

// Returns nothing if the object has no geometry that can be shown.
// For pDiffuse see ReadSlots.
std::optional<SLevelModel> ReadModel(const formats::CContainer& container, const formats::SContainerEntry& object,
                                     const toolkit::SLevelTextures* pTextures, const std::vector<float>* pDiffuse)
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
        model.vecHull = objectModel->polygons->vecExtraPoints;
    }
    else if (const std::optional<formats::STriangleModel>& triangles = objectModel->triangles)
    {
        model.mesh = BuildMesh(*triangles, mapping ? &*mapping : nullptr);
        model.vecHull = triangles->vecExtraPoints;
    }
    if (model.mesh.vecVertices.empty())
    {
        return std::nullopt;
    }
    if (mapping)
    {
        model.vecSlots = ReadSlots(container, mapping->uMaterialId, pTextures, pDiffuse);
        model.bOccluder = !model.vecSlots.empty() && std::all_of(model.vecSlots.begin(), model.vecSlots.end(),
                                                                 [](const SLevelSlot& slot) { return slot.bOccluder; });
    }
    return model;
}

bool NamesTexture(const SLevelModel& model)
{
    return std::any_of(model.vecSlots.begin(), model.vecSlots.end(),
                       [](const SLevelSlot& slot) { return slot.bNamesTexture; });
}

// Gives model, read from object, the textures of the object it is a copy of.
// The copies of animals have a material without texture names. The copy keeps
// its own points if its triangles are those of the template, else it gets the
// whole mesh of the template. pDiffuse belongs to the template, see ReadSlots.
// Changes nothing if the template has no textures either.
void TakeTexturesOfTemplate(const formats::CContainer& container, const formats::SContainerEntry& object,
                            const formats::SContainerEntry& templateObject, const toolkit::SLevelTextures* pTextures,
                            const std::vector<float>* pDiffuse, SLevelModel& model)
{
    auto templateModel = ReadModel(container, templateObject, pTextures, pDiffuse);
    if (!templateModel || !NamesTexture(*templateModel))
    {
        return;
    }
    const auto own = toolkit::ReadObjectModel(container, object);
    const auto other = toolkit::ReadObjectModel(container, templateObject);
    if (own && own->triangles && other && other->triangles && other->mapping &&
        own->triangles->vecIndices == other->triangles->vecIndices)
    {
        model.mesh = BuildMesh(*own->triangles, &*other->mapping);
    }
    else
    {
        model.mesh = std::move(templateModel->mesh);
        model.vecHull = std::move(templateModel->vecHull);
    }
    model.vecSlots = std::move(templateModel->vecSlots);
    model.bOccluder = templateModel->bOccluder;
    model.strTemplate = std::move(templateModel->strName);
}

// ReadModel for an object that may be a copy of the object pTemplate; nullptr
// if it is none. pDiffuse belongs to the object, pTemplateDiffuse to the
// template.
std::optional<SLevelModel> ReadModelOrCopy(const formats::CContainer& container, const formats::SContainerEntry& object,
                                           const formats::SContainerEntry* pTemplate,
                                           const toolkit::SLevelTextures* pTextures, const std::vector<float>* pDiffuse,
                                           const std::vector<float>* pTemplateDiffuse)
{
    auto model = ReadModel(container, object, pTextures, pDiffuse);
    // Without a material the object is not drawn, and a template does not
    // change that.
    if (model && pTemplate != nullptr && !model->vecSlots.empty() && !NamesTexture(*model))
    {
        TakeTexturesOfTemplate(container, object, *pTemplate, pTextures, pTemplateDiffuse, *model);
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

// Logs how far the textures could be loaded and matched.
void ReportTextures(const toolkit::SLevelTextures* pTextures, const std::string& strError)
{
    if (pTextures == nullptr)
    {
        LogWarning("Cannot load the textures: {}", strError);
    }
    else if (!pTextures->list.startValue)
    {
        LogWarning("The textures of the level cannot be matched to its materials");
    }
    else
    {
        LogInfo("Textures: {} images, start value {:08x}", pTextures->list.vecTextures.size(),
                *pTextures->list.startValue);
    }
}

} // namespace

std::optional<SLevelModel> ReadLevelModel(const formats::CContainer& container, const formats::SContainerEntry& object,
                                          const toolkit::SLevelTextures* pTextures,
                                          const formats::SContainerEntry* pTemplate)
{
    return ReadModelOrCopy(container, object, pTemplate, pTextures, nullptr, nullptr);
}

std::optional<SLevel> BuildLevel(const formats::CContainer& container,
                                 const std::vector<formats::SPlacement>& vecPlacements,
                                 const formats::SValueTable* pTable, const toolkit::SLevelTextures* pTextures,
                                 formats::CProgress* pProgress)
{
    SProperties properties;
    properties.vecNotDrawn.assign(vecPlacements.size(), false);
    properties.vecTrigger.assign(vecPlacements.size(), false);
    properties.vecVolumes.assign(vecPlacements.size(), std::nullopt);
    properties.vecWholeBody.assign(vecPlacements.size(), false);
    properties.vecTerrainObject.assign(vecPlacements.size(), false);
    // Block ID of an object to that of the object it is a copy of.
    std::unordered_map<std::uint32_t, std::uint32_t> templates;
    if (pTable != nullptr)
    {
        ReadPropertyValues(*pTable, vecPlacements, properties);
        templates = toolkit::FindModelTemplates(container, vecPlacements, *pTable);
    }
    const auto DiffuseOf = [&properties](std::uint32_t uObjectId) -> const std::vector<float>&
    {
        const auto it = properties.diffuse.find(uObjectId);
        return it != properties.diffuse.end() ? it->second : NO_DIFFUSE;
    };

    SLevel level;
    // Block ID of an object to its position in the models.
    std::unordered_map<std::uint32_t, std::size_t> modelNumbers;
    const auto IsObject = [](const formats::SContainerEntry& entry)
    { return entry.uType == static_cast<std::uint32_t>(formats::EBlockType::OBJECT); };
    const auto uObjects =
        static_cast<std::size_t>(std::count_if(container.GetEntries().begin(), container.GetEntries().end(), IsObject));
    formats::BeginPart(pProgress, "Building the models", uObjects);
    std::size_t uObject = 0;
    std::size_t uFromTemplate = 0;
    for (const formats::SContainerEntry& entry : container.GetEntries())
    {
        if (!IsObject(entry))
        {
            continue;
        }
        formats::SetDone(pProgress, uObject++);
        if (formats::IsCanceled(pProgress))
        {
            return std::nullopt;
        }
        const auto it = templates.find(entry.uId);
        const formats::SContainerEntry* pTemplate =
            it != templates.end() ? FindBlock(container, it->second, formats::EBlockType::OBJECT) : nullptr;
        const std::vector<float>& vecTemplateDiffuse = pTemplate != nullptr ? DiffuseOf(pTemplate->uId) : NO_DIFFUSE;
        if (auto model =
                ReadModelOrCopy(container, entry, pTemplate, pTextures, &DiffuseOf(entry.uId), &vecTemplateDiffuse))
        {
            uFromTemplate += model->strTemplate.empty() ? 0 : 1;
            modelNumbers.emplace(entry.uId, level.vecModels.size());
            level.vecModels.push_back(std::move(*model));
        }
    }
    if (level.vecModels.empty())
    {
        LogError("The level contains no models");
        return std::nullopt;
    }
    if (uFromTemplate != 0)
    {
        LogInfo("{} models take their textures from the model their property Mesh names", uFromTemplate);
    }

    for (std::size_t i = 0; i < vecPlacements.size(); ++i)
    {
        const formats::SPlacement& placement = vecPlacements[i];
        const auto it = modelNumbers.find(placement.uObjectId);
        if (it == modelNumbers.end())
        {
            continue;
        }
        const SLevelModel& model = level.vecModels[it->second];
        const bool bHidden = !model.bHasMapping || model.bOccluder || properties.vecNotDrawn[i];
        level.vecPlacements.push_back({it->second, placement.position, placement.rotation, placement.flScale, bHidden,
                                       i, properties.vecTrigger[i], properties.vecTerrainObject[i],
                                       properties.vecVolumes[i], properties.vecWholeBody[i]});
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
    level.strTerrainName = std::move(properties.strTerrainName);
    return level;
}

std::optional<SLevel> LoadLevel(const std::string& strPath, std::unique_ptr<toolkit::SLevelTextures>& upTextures)
{
    std::string strError;
    const auto container = toolkit::OpenLevel(toolkit::PathFromUtf8(strPath), strError);
    if (!container)
    {
        LogError("Cannot load '{}': {}", strPath, strError);
        return std::nullopt;
    }
    return LoadLevel(*container, strPath, upTextures);
}

std::optional<SLevel> LoadLevel(const formats::CContainer& container, const std::string& strPath,
                                std::unique_ptr<toolkit::SLevelTextures>& upTextures)
{
    upTextures = LoadLevelTextures(container, strPath);
    return LoadLevel(container, strPath, upTextures.get());
}

std::unique_ptr<toolkit::SLevelTextures> LoadLevelTextures(const formats::CContainer& container,
                                                           const std::string& strPath)
{
    std::string strError;
    auto upTextures = toolkit::LoadLevelTextures(toolkit::PathFromUtf8(strPath), container, strError);
    ReportTextures(upTextures.get(), strError);
    return upTextures;
}

std::optional<SLevel> LoadLevel(const formats::CContainer& container, const std::string& strPath,
                                const toolkit::SLevelTextures* pTextures, formats::CProgress* pProgress)
{
    formats::BeginPart(pProgress, "Reading the placements", 0);
    const SLevelBlocks blocks = ReadLevelBlocks(container);
    auto level =
        BuildLevel(container, blocks.vecPlacements, blocks.table ? &*blocks.table : nullptr, pTextures, pProgress);
    if (formats::IsCanceled(pProgress))
    {
        return std::nullopt;
    }
    if (!level)
    {
        LogError("Cannot show '{}'", strPath);
        return std::nullopt;
    }
    if (!level->strTerrainName.empty())
    {
        formats::BeginPart(pProgress, "Reading the terrain " + level->strTerrainName, 0);
        level->terrain = LoadTerrain(strPath, level->strTerrainName);
    }
    LogInfo("Level '{}': {} models, {} placements", strPath, level->vecModels.size(), level->vecPlacements.size());
    return level;
}

} // namespace amber
