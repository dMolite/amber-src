/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    model_viewer.cpp
 * Purpose: Loading of the models, camera control and drawing.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/model_viewer.hpp"

#include "core/frame_timer.hpp"
#include "core/log.hpp"
#include "formats/binary_read.hpp"
#include "formats/container.hpp"
#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/material.hpp"
#include "formats/region.hpp"
#include "formats/szdd.hpp"
#include "formats/triangle_model.hpp"
#include "formats/value_table.hpp"
#include "input/input.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <unordered_map>
#include <variant>

namespace amber
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.005F; // radians per pixel
constexpr float TURN_SPEED = 0.5F;          // radians per second
constexpr float MAX_PITCH = 1.5F;           // just short of straight up
constexpr float ZOOM_PER_STEP = 0.02F;
constexpr float MIN_DISTANCE = 1.2F;
constexpr float MAX_DISTANCE = 20.0F;
constexpr float VERTICAL_FOV = 0.8F;

// An object block refers to its geometry with its second value and to its
// mapping with its third.
constexpr std::size_t OBJECT_GEOMETRY_OFFSET = 4;
constexpr std::size_t OBJECT_MAPPING_OFFSET = 8;

// Shown for models without a material.
constexpr SVector3 GREY = {128.0F / 255.0F, 128.0F / 255.0F, 128.0F / 255.0F};

// The values of the property "Diffuse" for each object, by its block ID. They
// take part in the names of the textures.
using DiffuseValues = std::unordered_map<std::uint32_t, std::vector<float>>;

const formats::SContainerEntry* FindBlock(const formats::CContainer& container, std::uint32_t uId,
                                          formats::EBlockType eType)
{
    const formats::SContainerEntry* pEntry = container.FindById(uId);
    return pEntry != nullptr && pEntry->uType == static_cast<std::uint32_t>(eType) ? pEntry : nullptr;
}

DiffuseValues CollectDiffuseValues(const formats::CContainer& container)
{
    DiffuseValues values;
    for (const formats::SContainerEntry& entry : container.GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::REGION))
        {
            continue;
        }
        std::string strError;
        const auto region = formats::ParseRegion(container.GetData(entry), strError);
        if (!region)
        {
            LogWarning("Cannot read the placements: {}", strError);
            continue;
        }
        const formats::SContainerEntry* pTable =
            FindBlock(container, region->uValueTableId, formats::EBlockType::VALUE_TABLE);
        if (pTable == nullptr)
        {
            continue;
        }
        const auto table = formats::ParseValueTable(container.GetData(*pTable), strError);
        if (!table)
        {
            LogWarning("Cannot read the value table: {}", strError);
            continue;
        }
        for (const formats::SPlacement& placement : region->vecPlacements)
        {
            if (placement.uPropertySet == 0)
            {
                continue;
            }
            const formats::SValue* pValue = formats::FindMember(*table, placement.uPropertySet, "Diffuse");
            const float* pDiffuse = pValue != nullptr ? std::get_if<float>(&pValue->content) : nullptr;
            if (pDiffuse == nullptr)
            {
                continue;
            }
            std::vector<float>& vecValues = values[placement.uObjectId];
            if (std::find(vecValues.begin(), vecValues.end(), *pDiffuse) == vecValues.end())
            {
                vecValues.push_back(*pDiffuse);
            }
        }
    }
    return values;
}

std::vector<CModelViewer::SSlot> ReadSlots(const formats::CContainer& container, std::uint32_t uMaterialId,
                                           const CLevelTextures& textures, const std::vector<float>& vecDiffuse)
{
    std::vector<CModelViewer::SSlot> vecSlots;
    const formats::SContainerEntry* pEntry = FindBlock(container, uMaterialId, formats::EBlockType::MATERIAL);
    if (pEntry == nullptr)
    {
        return vecSlots;
    }
    std::string strError;
    const auto material = formats::ParseMaterial(container.GetData(*pEntry), strError);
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
            uTextureId = textures.Find(*pFirst, pThird != nullptr ? *pThird : std::string(), vecDiffuse);
        }
        vecSlots.push_back({colour, uTextureId, bNamesTexture});
    }
    return vecSlots;
}

// Returns nothing if the object has no geometry that can be shown.
std::optional<CModelViewer::SModel> ReadModel(const formats::CContainer& container,
                                              const formats::SContainerEntry& object, const CLevelTextures& textures,
                                              const DiffuseValues& diffuse)
{
    if (object.uSize < OBJECT_MAPPING_OFFSET + 4)
    {
        return std::nullopt;
    }
    const std::span<const std::uint8_t> objectData = container.GetData(object);
    const formats::SContainerEntry* pGeometry =
        container.FindById(formats::ReadU32(objectData, OBJECT_GEOMETRY_OFFSET));
    const std::string* pName = container.FindName(object.uKey);
    if (pGeometry == nullptr || pName == nullptr)
    {
        return std::nullopt;
    }

    // Objects without a mapping have no material, for example trigger volumes.
    std::string strError;
    std::optional<formats::SMapping> mapping;
    const formats::SContainerEntry* pMapping =
        FindBlock(container, formats::ReadU32(objectData, OBJECT_MAPPING_OFFSET), formats::EBlockType::MAPPING);
    if (pMapping != nullptr)
    {
        mapping = formats::ParseMapping(container.GetData(*pMapping), strError);
    }

    CModelViewer::SModel model{*pName, {}, {}, mapping.has_value()};
    // A block is exactly one of the two kinds of model.
    const std::span<const std::uint8_t> data = container.GetData(*pGeometry);
    if (const auto polygons = formats::ParseGeometry(data, strError))
    {
        model.mesh = BuildMesh(*polygons);
    }
    else if (const auto triangles = formats::ParseTriangleModel(data, strError))
    {
        model.mesh = BuildMesh(*triangles, mapping ? &*mapping : nullptr);
    }
    if (model.mesh.vecVertices.empty())
    {
        return std::nullopt;
    }
    if (mapping)
    {
        const auto it = diffuse.find(object.uId);
        model.vecSlots = ReadSlots(container, mapping->uMaterialId, textures,
                                   it != diffuse.end() ? it->second : std::vector<float>());
    }
    return model;
}

std::string ToLower(std::string strText)
{
    std::transform(strText.begin(), strText.end(), strText.begin(),
                   [](unsigned char uCharacter) { return static_cast<char>(std::tolower(uCharacter)); });
    return strText;
}

std::optional<formats::CContainer> OpenContainer(const std::string& strPath)
{
    std::size_t uSize = 0;
    void* pFile = SDL_LoadFile(strPath.c_str(), &uSize);
    if (pFile == nullptr)
    {
        LogError("Cannot read '{}': {}", strPath, SDL_GetError());
        return std::nullopt;
    }
    const auto* pBytes = static_cast<const std::uint8_t*>(pFile);
    std::vector<std::uint8_t> vecData(pBytes, pBytes + uSize);
    SDL_free(pFile);

    std::string strError;
    if (formats::IsSzdd(vecData))
    {
        auto unpacked = formats::UnpackSzdd(vecData, strError);
        if (!unpacked)
        {
            LogError("Cannot unpack '{}': {}", strPath, strError);
            return std::nullopt;
        }
        vecData = std::move(*unpacked);
    }

    auto container = formats::CContainer::Parse(std::move(vecData), strError);
    if (!container)
    {
        LogError("Cannot load '{}': {}", strPath, strError);
    }
    return container;
}

} // namespace

bool CModelViewer::Load(const std::string& strPath, const std::string& strObject)
{
    const auto container = OpenContainer(strPath);
    if (!container)
    {
        return false;
    }

    // Without textures the models are shown in the colours of their materials.
    if (!m_textures.Load(strPath))
    {
        m_eStyle = ERenderStyle::FLAT;
    }
    const DiffuseValues diffuse = CollectDiffuseValues(*container);

    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::OBJECT))
        {
            continue;
        }
        if (auto model = ReadModel(*container, entry, m_textures, diffuse))
        {
            m_vecModels.push_back(std::move(*model));
        }
    }

    if (m_vecModels.empty())
    {
        LogError("'{}' contains no models", strPath);
        return false;
    }
    LogInfo("Model viewer: {} models in '{}'", m_vecModels.size(), strPath);

    if (!m_renderer.Create())
    {
        return false;
    }

    std::size_t uStart = 0;
    if (!strObject.empty())
    {
        const std::string strWanted = ToLower(strObject);
        // A name that matches completely wins over one that only contains it.
        auto it = std::find_if(m_vecModels.begin(), m_vecModels.end(),
                               [&strWanted](const SModel& model) { return ToLower(model.strName) == strWanted; });
        if (it == m_vecModels.end())
        {
            it = std::find_if(m_vecModels.begin(), m_vecModels.end(), [&strWanted](const SModel& model)
                              { return ToLower(model.strName).find(strWanted) != std::string::npos; });
        }
        if (it != m_vecModels.end())
        {
            uStart = static_cast<std::size_t>(it - m_vecModels.begin());
        }
        else
        {
            LogWarning("No model name contains '{}'", strObject);
        }
    }
    Select(uStart);
    return true;
}

void CModelViewer::Update(const CInput& input, bool bMouseCaptured, float flMouseX, float flMouseY)
{
    const std::size_t uCount = m_vecModels.size();
    if (input.WasPressed(EAction::NEXT_ITEM))
    {
        Select((m_uCurrent + 1) % uCount);
    }
    if (input.WasPressed(EAction::PREVIOUS_ITEM))
    {
        Select((m_uCurrent + uCount - 1) % uCount);
    }
    if (input.WasPressed(EAction::JUMP))
    {
        m_bWireframe = !m_bWireframe;
    }
    if (input.WasPressed(EAction::TOGGLE_TEXTURES))
    {
        m_eStyle = m_eStyle == ERenderStyle::FLAT ? ERenderStyle::TEXTURED : ERenderStyle::FLAT;
    }

    m_flPreviousYaw = m_flYaw;
    if (bMouseCaptured)
    {
        m_flYaw -= flMouseX * MOUSE_SENSITIVITY;
        m_flPitch = std::clamp(m_flPitch + flMouseY * MOUSE_SENSITIVITY, -MAX_PITCH, MAX_PITCH);
    }
    else
    {
        m_flYaw += TURN_SPEED * static_cast<float>(CFrameTimer::TICK_SECONDS);
    }

    float flMoveX = 0.0F;
    float flMoveY = 0.0F;
    input.GetMoveAxis(flMoveX, flMoveY);
    m_flDistance = std::clamp(m_flDistance * (1.0F - flMoveY * ZOOM_PER_STEP), MIN_DISTANCE, MAX_DISTANCE);
}

void CModelViewer::Render(int iWidth, int iHeight, double dAlpha) const
{
    gl::Viewport(0, 0, iWidth, iHeight);
    gl::ClearColor(0.08F, 0.08F, 0.10F, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (iWidth <= 0 || iHeight <= 0)
    {
        return;
    }

    // Between the last two steps, so that the rotation is smooth.
    const float flYaw = std::lerp(m_flPreviousYaw, m_flYaw, static_cast<float>(dAlpha));
    const float flRadius = std::max(m_bounds.flRadius, 0.001F);
    const float flDistance = m_flDistance * flRadius;

    // Z is taken as up, which makes the models stand upright.
    const SVector3 toCamera = {std::cos(m_flPitch) * std::sin(flYaw), -std::cos(m_flPitch) * std::cos(flYaw),
                               std::sin(m_flPitch)};
    const SVector3 eye = m_bounds.center + toCamera * flDistance;

    const SMatrix4 view = LookAt(eye, m_bounds.center, {0.0F, 0.0F, 1.0F});
    const float flAspect = static_cast<float>(iWidth) / static_cast<float>(iHeight);
    const SMatrix4 projection = Perspective(VERTICAL_FOV, flAspect, flRadius * 0.05F, flDistance + flRadius * 4.0F);

    // The light shines from slightly above the camera.
    const SVector3 light = Normalize(toCamera + SVector3{0.0F, 0.0F, 0.5F});
    m_renderer.Draw(Multiply(projection, view), light, m_eStyle, m_bWireframe);
}

std::string CModelViewer::GetTitle() const
{
    const SModel& model = m_vecModels[m_uCurrent];
    std::string strNote;
    if (!model.bHasMapping)
    {
        strNote = " - no material";
    }
    else if (m_eStyle == ERenderStyle::TEXTURED && m_uMissingTextures != 0)
    {
        strNote = std::format(" - {} textures not shown", m_uMissingTextures);
    }
    return std::format("Amber Render - {} ({}/{}) - {}{}", model.strName, m_uCurrent + 1, m_vecModels.size(),
                       m_eStyle == ERenderStyle::FLAT ? "flat shaded" : "textured", strNote);
}

void CModelViewer::Select(std::size_t uModel)
{
    m_uCurrent = uModel;
    const SModel& model = m_vecModels[uModel];
    m_bounds = ComputeBounds(model.mesh.vecVertices);

    // Textures are decoded only for the shown model. The surfaces point into
    // vecImages, which therefore must not move.
    std::vector<formats::SImage> vecImages;
    vecImages.reserve(model.mesh.vecParts.size());
    std::vector<SSurface> vecSurfaces;
    m_uMissingTextures = 0;
    for (const SMeshPart& part : model.mesh.vecParts)
    {
        SSurface surface = {GREY, nullptr};
        if (part.uMaterialSlot < model.vecSlots.size())
        {
            const SSlot& slot = model.vecSlots[part.uMaterialSlot];
            surface.colour = slot.colour;
            std::optional<formats::SImage> image;
            if (slot.uTextureId)
            {
                image = m_textures.Decode(*slot.uTextureId);
            }
            if (image)
            {
                vecImages.push_back(std::move(*image));
                surface.pImage = &vecImages.back();
            }
            else if (slot.bNamesTexture)
            {
                ++m_uMissingTextures;
            }
        }
        vecSurfaces.push_back(surface);
    }
    m_renderer.Upload(model.mesh, vecSurfaces);
    LogInfo("Model {}: '{}', {} triangles, {} textures, {} not shown", uModel + 1, model.strName,
            model.mesh.vecVertices.size() / 3, vecImages.size(), m_uMissingTextures);
}

} // namespace amber
