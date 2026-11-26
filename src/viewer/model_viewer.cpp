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
#include "formats/szdd.hpp"
#include "formats/triangle_model.hpp"
#include "input/input.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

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

// Objects without a mapping have no material, for example trigger volumes.
bool HasMapping(const formats::CContainer& container, const formats::SContainerEntry& object)
{
    if (object.uSize < OBJECT_MAPPING_OFFSET + 4)
    {
        return false;
    }
    const std::uint32_t uId = formats::ReadU32(container.GetData(object), OBJECT_MAPPING_OFFSET);
    const formats::SContainerEntry* pMapping = container.FindById(uId);
    return pMapping != nullptr && pMapping->uType == static_cast<std::uint32_t>(formats::EBlockType::MAPPING);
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

    for (const formats::SContainerEntry& entry : container->GetEntries())
    {
        if (entry.uType != static_cast<std::uint32_t>(formats::EBlockType::OBJECT) ||
            entry.uSize < OBJECT_GEOMETRY_OFFSET + 4)
        {
            continue;
        }
        const std::uint32_t uGeometryId = formats::ReadU32(container->GetData(entry), OBJECT_GEOMETRY_OFFSET);
        const formats::SContainerEntry* pGeometry = container->FindById(uGeometryId);
        if (pGeometry == nullptr)
        {
            continue;
        }

        // A block is exactly one of the two kinds of model.
        const std::span<const std::uint8_t> data = container->GetData(*pGeometry);
        std::vector<SMeshVertex> vecTriangles;
        std::string strError;
        if (const auto polygons = formats::ParseGeometry(data, strError))
        {
            vecTriangles = BuildTriangles(*polygons);
        }
        else if (const auto triangles = formats::ParseTriangleModel(data, strError))
        {
            vecTriangles = BuildTriangles(*triangles);
        }

        const std::string* pName = container->FindName(entry.uKey);
        if (!vecTriangles.empty() && pName != nullptr)
        {
            m_vecModels.push_back({*pName, std::move(vecTriangles), HasMapping(*container, entry)});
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
    m_renderer.Draw(Multiply(projection, view), light, m_bWireframe);
}

std::string CModelViewer::GetTitle() const
{
    const SModel& model = m_vecModels[m_uCurrent];
    return std::format("Amber Render - {} ({}/{}){}", model.strName, m_uCurrent + 1, m_vecModels.size(),
                       model.bHasMapping ? "" : " - no material");
}

void CModelViewer::Select(std::size_t uModel)
{
    m_uCurrent = uModel;
    const SModel& model = m_vecModels[uModel];
    m_bounds = ComputeBounds(model.vecTriangles);
    m_renderer.Upload(model.vecTriangles);
    LogInfo("Model {}: '{}', {} triangles", uModel + 1, model.strName, model.vecTriangles.size() / 3);
}

} // namespace amber
