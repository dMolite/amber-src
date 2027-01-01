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
#include "render/imgui_renderer.hpp"
#include "render/model_surfaces.hpp"
#include "render/render_state.hpp"
#include "toolkit/level.hpp"
#include "ui/theme.hpp"
#include "ui/toggle_button.hpp"
#include "ui/view_choices.hpp"
#include "world/level.hpp"

#include <imgui.h>

#include <cmath>
#include <format>

namespace amber::explorer
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.01F; // radians per pixel
// One step of the mouse wheel.
constexpr float ZOOM_STEP = 1.15F;

} // namespace

void CModelPanel::SetLevel(const formats::CContainer* pContainer, const toolkit::SLevelTextures* pTextures)
{
    m_pContainer = pContainer;
    m_pTextures = pTextures;
    ForgetModel();
    // Without textures the models are shown flat.
    m_eStyle = m_pTextures != nullptr && m_pTextures->finder ? ERenderStyle::TEXTURED : ERenderStyle::FLAT;
}

void CModelPanel::SetStructure(const toolkit::SLevelStructure* pStructure)
{
    m_pStructure = pStructure;
    ForgetModel();
}

void CModelPanel::ForgetModel()
{
    m_uObjectId.reset();
    m_strName.clear();
    m_strError.clear();
    m_strTemplate.clear();
    m_uTriangles = 0;
    if (m_upRenderer)
    {
        m_upRenderer->Clear();
    }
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
    ForgetModel();
    m_uObjectId = pObject->uId;
    const formats::SContainerEntry* pTemplate = nullptr;
    if (m_pStructure != nullptr)
    {
        const auto it = m_pStructure->modelTemplates.find(pObject->uId);
        if (it != m_pStructure->modelTemplates.end())
        {
            pTemplate = toolkit::FindBlock(*m_pContainer, it->second, formats::EBlockType::OBJECT);
        }
    }
    const std::optional<SLevelModel> model = ReadLevelModel(*m_pContainer, *pObject, m_pTextures, pTemplate);
    if (!model)
    {
        const std::string* pName = m_pContainer->FindName(pObject->uKey);
        m_strName = pName != nullptr ? *pName : std::format("object {:08X}", pObject->uId);
        m_strError = "The object has no geometry that can be shown";
        LogWarning("No model for '{}'", m_strName);
        return true;
    }
    m_strName = model->strName;
    m_strTemplate = model->strTemplate;
    m_bHasMapping = model->bHasMapping;
    m_bounds = ComputeBounds(model->mesh.vecVertices);

    CTextureCache textures(*m_upRenderer, m_pTextures);
    m_upRenderer->SetInstances(m_upRenderer->AddModel(model->mesh, MakeSurfaces(*model, textures)), {IDENTITY});
    m_uTriangles = model->mesh.vecVertices.size() / 3;
    m_uTextures = textures.GetTextureCount();
    m_uMissingTextures = textures.GetMissingCount();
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
            ImGui::TextColored(ui::palette::TEXT_MUTED, "No file open");
        }
        else if (!m_uObjectId)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "Select an object, or its geometry, mapping or material");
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
    ImGui::TextColored(ui::palette::AMBER, "%s", m_strName.c_str());
    if (!m_strError.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, ui::palette::RUST_LIGHT);
        ImGui::TextWrapped("%s", m_strError.c_str());
        ImGui::PopStyleColor();
        return;
    }
    ImGui::SameLine();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "  %zu triangles, %zu textures", m_uTriangles, m_uTextures);
    if (!m_strTemplate.empty())
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_MUTED, "  from %s", m_strTemplate.c_str());
        ImGui::SetItemTooltip("The model has no textures of its own; its property Mesh names this one");
    }
    if (!m_bHasMapping)
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "  no material");
    }
    else if (m_uMissingTextures != 0)
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::RUST_LIGHT, "  %zu not shown", m_uMissingTextures);
    }
}

void CModelPanel::DrawToolbar()
{
    const bool bTextures = m_pTextures != nullptr && m_pTextures->finder;
    if (ui::DrawStyleChoice(m_eStyle, bTextures))
    {
        LogDebug("Model view: {}", GetStyleName(m_eStyle));
    }

    ImGui::SameLine(0.0F, ImGui::GetFontSize() * 2.0F);
    if (ui::ToggleButton("Wireframe", m_bWireframe, ui::palette::TEXT))
    {
        LogDebug("Model wireframe: {}", m_bWireframe ? "on" : "off");
    }
    ImGui::SameLine();
    if (ui::ToggleButton("Relief", m_bRelief, ui::palette::TEXT))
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
        ImGui::GetWindowDrawList()->AddImage(ImTextureRef(ToImGuiTexture(m_framebuffer)), min,
                                             ImVec2(min.x + size.x, min.y + size.y), ImVec2(0.0F, 1.0F),
                                             ImVec2(1.0F, 0.0F));
    }
    ImGui::TextColored(ui::palette::TEXT_DISABLED, "Drag to turn, mouse wheel zooms");
}

void CModelPanel::MoveCamera()
{
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0F))
    {
        const SMouseTurn turn = GetMouseTurn(m_cameraSettings, io.MouseDelta.x, io.MouseDelta.y, MOUSE_SENSITIVITY);
        m_camera.Turn(turn.flYaw, -turn.flPitch);
    }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0.0F)
    {
        m_camera.Zoom(std::pow(ZOOM_STEP, -io.MouseWheel));
    }
}

void CModelPanel::RenderModel() const
{
    const ImVec4& background = ui::palette::WOOD_DEEP;
    ClearPicture(m_framebuffer.GetWidth(), m_framebuffer.GetHeight(), {background.x, background.y, background.z});

    const float flAspect = static_cast<float>(m_framebuffer.GetWidth()) / static_cast<float>(m_framebuffer.GetHeight());
    const SOrbitView view = m_camera.GetView(m_bounds, flAspect);
    m_upRenderer->Draw(view.viewProjection, view.light, m_eStyle, m_bWireframe, {}, m_bRelief);
}

} // namespace amber::explorer
