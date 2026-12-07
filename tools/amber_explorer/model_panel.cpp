/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    model_panel.cpp
 * Purpose: The Model panel of the explorer, see model_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "model_panel.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "math/matrix.hpp"
#include "theme.hpp"
#include "toolkit/level.hpp"
#include "viewer/level.hpp"
#include "widgets.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace amber::explorer
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.01F; // radians per pixel
constexpr float MAX_PITCH = 1.5F;          // just short of straight up
// One step of the mouse wheel.
constexpr float ZOOM_STEP = 1.15F;
constexpr float MIN_DISTANCE = 1.2F;
constexpr float MAX_DISTANCE = 20.0F;
constexpr float VERTICAL_FOV = 0.8F;

ImTextureRef TextureRef(GLuint uTexture)
{
    return ImTextureRef(static_cast<ImTextureID>(uTexture));
}

} // namespace

void CModelPanel::SetLevel(const formats::CContainer* pContainer, const toolkit::SLevelTextures* pTextures)
{
    m_pContainer = pContainer;
    m_pTextures = pTextures;
    m_uObjectId.reset();
    m_strName.clear();
    m_strError.clear();
    m_uTriangles = 0;
    if (m_upRenderer)
    {
        m_upRenderer->Clear();
    }
    // Without textures the models are shown flat.
    m_eStyle = m_pTextures != nullptr && m_pTextures->finder ? ERenderStyle::TEXTURED : ERenderStyle::FLAT;
}

void CModelPanel::Reset()
{
    m_upRenderer.reset();
    m_framebuffer.Reset();
    m_uObjectId.reset();
    m_uTriangles = 0;
}

bool CModelPanel::Show(std::size_t uEntry)
{
    if (m_pContainer == nullptr || uEntry >= m_pContainer->GetEntries().size())
    {
        return false;
    }
    const formats::SContainerEntry* pObject =
        toolkit::FindModelObject(*m_pContainer, m_pContainer->GetEntries()[uEntry]);
    if (pObject == nullptr)
    {
        return false;
    }
    if (pObject->uId == m_uObjectId)
    {
        return true;
    }
    if (!m_upRenderer)
    {
        auto upRenderer = std::make_unique<CSceneRenderer>();
        if (!upRenderer->Create())
        {
            return false;
        }
        m_upRenderer = std::move(upRenderer);
    }

    const CStopwatch buildTime;
    m_uObjectId = pObject->uId;
    m_strName.clear();
    m_strError.clear();
    m_uTriangles = 0;
    m_upRenderer->Clear();
    const std::optional<SLevelModel> model = ReadLevelModel(*m_pContainer, *pObject, m_pTextures);
    if (!model)
    {
        const std::string* pName = m_pContainer->FindName(pObject->uKey);
        m_strName = pName != nullptr ? *pName : std::format("object {:08X}", pObject->uId);
        m_strError = "The object has no geometry that can be shown";
        LogWarning("No model for '{}'", m_strName);
        return true;
    }
    m_strName = model->strName;
    m_bHasMapping = model->bHasMapping;
    m_bounds = ComputeBounds(model->mesh.vecVertices);

    CLevelUploader uploader(*m_upRenderer, m_pTextures);
    SMatrix4 identity;
    identity.flValues = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                         0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    m_upRenderer->SetInstances(uploader.Add(*model), {identity});
    m_uTriangles = model->mesh.vecVertices.size() / 3;
    m_uTextures = uploader.GetTextureCount();
    m_uMissingTextures = uploader.GetMissingCount();
    LogDebug("Showing model '{}': {} triangles, {} textures, {} not shown, built in {:.1f} ms", m_strName, m_uTriangles,
             m_uTextures, m_uMissingTextures, buildTime.GetMilliseconds());
    return true;
}

void CModelPanel::Draw(const char* szName, bool* pOpen)
{
    if (ImGui::Begin(szName, pOpen, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        if (m_pContainer == nullptr)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "No file open");
        }
        else if (!m_uObjectId)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "Select an object, or its geometry, mapping or material");
        }
        else
        {
            DrawHeader();
            if (HasModel())
            {
                DrawToolbar();
                DrawView();
            }
        }
    }
    ImGui::End();
}

// The name of the object and what its model is made of.
void CModelPanel::DrawHeader() const
{
    ImGui::TextColored(palette::AMBER, "%s", m_strName.c_str());
    if (!m_strError.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, palette::RUST_LIGHT);
        ImGui::TextWrapped("%s", m_strError.c_str());
        ImGui::PopStyleColor();
        return;
    }
    ImGui::SameLine();
    ImGui::TextColored(palette::TEXT_MUTED, "  %zu triangles, %zu textures", m_uTriangles, m_uTextures);
    if (!m_bHasMapping)
    {
        ImGui::SameLine();
        ImGui::TextColored(palette::TEXT_DISABLED, "  no material");
    }
    else if (m_uMissingTextures != 0)
    {
        ImGui::SameLine();
        ImGui::TextColored(palette::RUST_LIGHT, "  %zu not shown", m_uMissingTextures);
    }
}

void CModelPanel::DrawToolbar()
{
    const bool bTextures = m_pTextures != nullptr && m_pTextures->finder;
    int iStyle = static_cast<int>(m_eStyle);
    ImGui::BeginDisabled(!bTextures);
    ImGui::RadioButton("Textured", &iStyle, static_cast<int>(ERenderStyle::TEXTURED));
    ImGui::SetItemTooltip(bTextures ? "Textures and colours of the materials" : "The level has no textures");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::RadioButton("Flat", &iStyle, static_cast<int>(ERenderStyle::FLAT));
    ImGui::SetItemTooltip("One colour, every triangle evenly lit");
    if (iStyle != static_cast<int>(m_eStyle))
    {
        m_eStyle = static_cast<ERenderStyle>(iStyle);
        LogDebug("Model view: {}", m_eStyle == ERenderStyle::FLAT ? "flat" : "textured");
    }

    ImGui::SameLine(0.0F, ImGui::GetFontSize() * 2.0F);
    if (ToggleButton("Wireframe", m_bWireframe, palette::TEXT))
    {
        LogDebug("Model wireframe: {}", m_bWireframe ? "on" : "off");
    }
    ImGui::SameLine();
    if (ToggleButton("Relief", m_bRelief, palette::TEXT))
    {
        LogDebug("Model relief: {}", m_bRelief ? "on" : "off");
    }
    ImGui::SetItemTooltip("Light textures with a relief by it");
}

void CModelPanel::DrawView()
{
    // One line below the picture tells how to move the camera.
    const float flHintHeight = ImGui::GetTextLineHeightWithSpacing();
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 size(available.x, available.y - flHintHeight);
    if (size.x < 1.0F || size.y < 1.0F)
    {
        return;
    }
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("view", size);
    MoveCamera();

    // In pixels of the screen, which may be more than units of Dear ImGui.
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    if (m_framebuffer.Resize(static_cast<int>(size.x * scale.x), static_cast<int>(size.y * scale.y)))
    {
        m_framebuffer.Bind();
        RenderModel();
        CFramebuffer::BindWindow();
        // The rows of OpenGL run upwards.
        ImGui::GetWindowDrawList()->AddImage(TextureRef(m_framebuffer.GetColourTexture()), min,
                                             ImVec2(min.x + size.x, min.y + size.y), ImVec2(0.0F, 1.0F),
                                             ImVec2(1.0F, 0.0F));
    }
    ImGui::TextColored(palette::TEXT_DISABLED, "Drag to turn, mouse wheel zooms");
}

void CModelPanel::MoveCamera()
{
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0F))
    {
        m_flYaw -= io.MouseDelta.x * MOUSE_SENSITIVITY;
        m_flPitch = std::clamp(m_flPitch + (io.MouseDelta.y * MOUSE_SENSITIVITY), -MAX_PITCH, MAX_PITCH);
    }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0.0F)
    {
        m_flDistance = std::clamp(m_flDistance * std::pow(ZOOM_STEP, -io.MouseWheel), MIN_DISTANCE, MAX_DISTANCE);
    }
}

void CModelPanel::RenderModel() const
{
    const ImVec4& background = palette::WOOD_DEEP;
    gl::ClearColor(background.x, background.y, background.z, 1.0F);
    gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float flRadius = std::max(m_bounds.flRadius, 0.001F);
    const float flDistance = m_flDistance * flRadius;
    // Z is taken as up, which makes the models stand upright.
    const SVector3 toCamera = {std::cos(m_flPitch) * std::sin(m_flYaw), -std::cos(m_flPitch) * std::cos(m_flYaw),
                               std::sin(m_flPitch)};
    const SVector3 eye = m_bounds.center + toCamera * flDistance;
    const SMatrix4 view = LookAt(eye, m_bounds.center, {0.0F, 0.0F, 1.0F});
    const float flAspect = static_cast<float>(m_framebuffer.GetWidth()) / static_cast<float>(m_framebuffer.GetHeight());
    const SMatrix4 projection = Perspective(VERTICAL_FOV, flAspect, flRadius * 0.05F, flDistance + flRadius * 4.0F);
    // The light shines from slightly above the camera.
    const SVector3 light = Normalize(toCamera + SVector3{0.0F, 0.0F, 0.5F});
    m_upRenderer->Draw(Multiply(projection, view), light, m_eStyle, m_bWireframe, {}, m_bRelief);
    // Dear ImGui draws the panels filled.
    gl::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    gl::Disable(GL_DEPTH_TEST);
}

} // namespace amber::explorer
