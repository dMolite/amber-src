/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_panel.cpp
 * Purpose: The Level panel of the explorer, see level_panel.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "level_panel.hpp"

#include "core/log.hpp"
#include "core/stopwatch.hpp"
#include "theme.hpp"
#include "toolkit/files.hpp"
#include "widgets.hpp"

#include <imgui.h>

#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <utility>

namespace amber::explorer
{

namespace
{

constexpr float MOUSE_SENSITIVITY = 0.005F; // radians per pixel
// How long one step of the mouse wheel flies forward, in seconds.
constexpr float WHEEL_SECONDS = 0.4F;
// Time of a frame spent uploading the level, so that the dialog keeps moving.
constexpr double UPLOAD_MILLISECONDS = 30.0;

ImTextureRef TextureRef(GLuint uTexture)
{
    return ImTextureRef(static_cast<ImTextureID>(uTexture));
}

// Half the length of the arms of the crosshair, in units of Dear ImGui.
constexpr float CROSSHAIR_SIZE = 7.0F;

// True if the vectors differ by more than a little.
bool Differs(const SVector3& a, const SVector3& b)
{
    constexpr float EPSILON = 1e-4F;
    return std::abs(a.flX - b.flX) > EPSILON || std::abs(a.flY - b.flY) > EPSILON || std::abs(a.flZ - b.flZ) > EPSILON;
}

// 1 while the key is held, else 0.
float KeyValue(ImGuiKey eKey)
{
    return ImGui::IsKeyDown(eKey) ? 1.0F : 0.0F;
}

} // namespace

void CLevelPanel::SetLevel(const formats::CContainer* pContainer, const std::string& strPath,
                           const toolkit::SLevelTextures* pTextures, const std::string& strHint)
{
    // Also across a call without textures that comes first when they change.
    const bool bSameLevel = pContainer != nullptr && strPath == m_strPath;
    m_bKeepCamera = bSameLevel && (m_upScene != nullptr || m_bKeepCamera);
    m_pContainer = pContainer;
    m_strPath = pContainer != nullptr ? strPath : std::string();
    m_strName = toolkit::PathToUtf8(toolkit::PathFromUtf8(m_strPath).filename());
    m_pTextures = pTextures;
    m_strHint = strHint;
    m_upScene.reset();
    m_bFailed = false;
    m_bCanceled = false;
    m_bAimValid = false;
    ++m_uGeneration;
}

void CLevelPanel::SetStructure(const toolkit::SLevelStructure* pStructure)
{
    m_pStructure = pStructure;
    m_bAimValid = false;
}

void CLevelPanel::ApplySettings()
{
    if (!m_settings)
    {
        // The first scene tells the defaults; a scene without textures is
        // flat, but the next one may have them.
        m_settings = SSettings{ERenderStyle::TEXTURED, m_upScene->IsShowingHidden(), m_upScene->GetTerrainView(),
                               m_upScene->HasAtmosphere(), m_upScene->HasRelief()};
        return;
    }
    // Without textures the scene stays flat.
    if (m_upScene->GetStyle() != ERenderStyle::FLAT)
    {
        m_upScene->SetStyle(m_settings->eStyle);
    }
    m_upScene->SetShowHidden(m_settings->bShowHidden);
    ETerrainView eView = m_settings->eTerrainView;
    if (eView == ETerrainView::SURFACE && !m_upScene->HasSurface())
    {
        eView = ETerrainView::GRID;
    }
    m_upScene->SetTerrainView(eView);
    m_upScene->SetAtmosphere(m_settings->bAtmosphere);
    m_upScene->SetRelief(m_settings->bRelief);
}

void CLevelPanel::Reset()
{
    m_upScene.reset();
    m_framebuffer.Reset();
}

void CLevelPanel::StartLoading(CLoader& loader)
{
    // Shared by the work, the steps on the main thread and the finish.
    auto data = std::make_shared<std::optional<SLevelSceneData>>();
    auto upScene = std::make_shared<std::unique_ptr<CLevelScene>>();
    const formats::CContainer* pContainer = m_pContainer;
    const toolkit::SLevelTextures* pTextures = m_pTextures;
    const std::string strPath = m_strPath;
    const std::size_t uGeneration = m_uGeneration;
    const auto Work = [data, pContainer, pTextures, strPath](formats::CProgress& progress)
    {
        progress.BeginStep("Preparing the level view");
        *data = CLevelScene::Prepare(*pContainer, strPath, pTextures, &progress);
    };
    const auto Upload = [data, upScene](formats::CProgress& progress)
    {
        if (!*upScene)
        {
            if (!*data)
            {
                return true;
            }
            progress.BeginStep("Uploading to the graphics card");
            auto scene = std::make_unique<CLevelScene>();
            const bool bStarted = scene->BeginUpload(std::move(**data));
            data->reset();
            if (!bStarted)
            {
                return true;
            }
            progress.BeginPart("Uploading the models and their textures", scene->GetUploadCount());
            *upScene = std::move(scene);
        }
        // Only a part of the frame, so that the dialog keeps moving.
        const CStopwatch frameTime;
        bool bDone = false;
        while (!bDone && frameTime.GetMilliseconds() < UPLOAD_MILLISECONDS)
        {
            bDone = (*upScene)->UploadNext();
        }
        progress.SetDone((*upScene)->GetUploadsDone());
        return bDone;
    };
    const auto Finish = [this, upScene, uGeneration](bool bCanceled)
    {
        m_bLoading = false;
        // The level changed meanwhile.
        if (uGeneration != m_uGeneration)
        {
            return;
        }
        if (bCanceled)
        {
            m_bCanceled = true;
            LogInfo("Level view of '{}' canceled", m_strPath);
            return;
        }
        if (!*upScene)
        {
            m_bFailed = true;
            LogError("Cannot show the level '{}'", m_strPath);
            return;
        }
        m_upScene = std::move(*upScene);
        ApplySettings();
        if (!m_bKeepCamera)
        {
            m_camera = m_upScene->GetStartCamera("");
        }
        LogDebug("Level view: {} of {} placements shown", m_upScene->GetShownPlacements(),
                 m_upScene->GetLevel().vecPlacements.size());
    };
    m_bLoading = loader.Start(m_strName + " (level view)", 2, Work, Finish, Upload);
}

void CLevelPanel::Draw(const char* szName, bool* pOpen, CLoader& loader)
{
    if (ImGui::Begin(szName, pOpen, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        if (m_pContainer == nullptr)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "%s", m_strHint.empty() ? "No file open" : m_strHint.c_str());
        }
        else if (m_bFailed)
        {
            ImGui::TextColored(palette::RUST_LIGHT, "The level cannot be shown, see the Log panel");
        }
        else if (m_bCanceled)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "Loading the level view was canceled");
            if (ImGui::Button("Load Again"))
            {
                m_bCanceled = false;
            }
        }
        else if (!m_upScene)
        {
            ImGui::TextColored(palette::TEXT_MUTED, "Loading the level ...");
            if (!m_bLoading && !loader.IsBusy())
            {
                StartLoading(loader);
            }
        }
        else
        {
            DrawHeader();
            DrawToolbar();
            DrawView();
        }
    }
    ImGui::End();
}

// The name of the level and how much of it is shown.
void CLevelPanel::DrawHeader() const
{
    ImGui::TextColored(palette::AMBER, "%s", m_strName.c_str());
    ImGui::SameLine();
    const SLevel& level = m_upScene->GetLevel();
    ImGui::TextColored(palette::TEXT_MUTED, "  %zu of %zu placements shown, %zu models",
                       m_upScene->GetShownPlacements(), level.vecPlacements.size(), level.vecModels.size());
    if (m_pTextures == nullptr || !m_pTextures->finder)
    {
        ImGui::SameLine();
        ImGui::TextColored(palette::TEXT_DISABLED, "  no textures");
    }
}

void CLevelPanel::DrawToolbar()
{
    const bool bTextures = m_pTextures != nullptr && m_pTextures->finder;
    SSettings& settings = *m_settings;
    int iStyle = static_cast<int>(m_upScene->GetStyle());
    ImGui::BeginDisabled(!bTextures);
    ImGui::RadioButton("Textured", &iStyle, static_cast<int>(ERenderStyle::TEXTURED));
    ImGui::SetItemTooltip(bTextures ? "Textures and colors of the materials" : "The level has no textures");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::RadioButton("Flat", &iStyle, static_cast<int>(ERenderStyle::FLAT));
    ImGui::SetItemTooltip("One color, every triangle evenly lit");
    if (iStyle != static_cast<int>(m_upScene->GetStyle()))
    {
        settings.eStyle = static_cast<ERenderStyle>(iStyle);
        m_upScene->SetStyle(settings.eStyle);
        LogDebug("Level view: {}", settings.eStyle == ERenderStyle::FLAT ? "flat" : "textured");
    }

    ImGui::SameLine(0.0F, ImGui::GetFontSize() * 2.0F);
    if (ToggleButton("Hidden Objects", settings.bShowHidden, palette::TEXT))
    {
        m_upScene->SetShowHidden(settings.bShowHidden);
        m_bAimValid = false;
        LogDebug("Level view: hidden objects {}", settings.bShowHidden ? "shown" : "not shown");
    }
    ImGui::SetItemTooltip("Occluders, triggers and other objects the game does not draw, in a helper color");

    ImGui::SameLine(0.0F, ImGui::GetFontSize() * 2.0F);
    ImGui::BeginDisabled(!m_upScene->HasTerrain());
    ImGui::TextColored(palette::TEXT_MUTED, "Terrain");
    ImGui::SameLine();
    int iTerrain = static_cast<int>(m_upScene->GetTerrainView());
    ImGui::RadioButton("Off", &iTerrain, static_cast<int>(ETerrainView::OFF));
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_upScene->HasSurface());
    ImGui::RadioButton("Surface", &iTerrain, static_cast<int>(ETerrainView::SURFACE));
    ImGui::SetItemTooltip(m_upScene->HasSurface() ? "The ground with the flat objects laid onto it"
                                                  : "No surface could be built from the terrain");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::RadioButton("Grid", &iTerrain, static_cast<int>(ETerrainView::GRID));
    ImGui::SetItemTooltip("The edges of the terrain cells");
    ImGui::EndDisabled();
    if (iTerrain != static_cast<int>(m_upScene->GetTerrainView()))
    {
        settings.eTerrainView = static_cast<ETerrainView>(iTerrain);
        m_upScene->SetTerrainView(settings.eTerrainView);
        m_bAimValid = false;
    }

    ImGui::SameLine(0.0F, ImGui::GetFontSize() * 2.0F);
    if (ToggleButton("Atmosphere", settings.bAtmosphere, palette::TEXT))
    {
        m_upScene->SetAtmosphere(settings.bAtmosphere);
    }
    ImGui::SetItemTooltip("Fog and sky as the level sets them");
    ImGui::SameLine();
    if (ToggleButton("Relief", settings.bRelief, palette::TEXT))
    {
        m_upScene->SetRelief(settings.bRelief);
    }
    ImGui::SetItemTooltip("Light textures with a relief by it");
}

void CLevelPanel::UpdateAim()
{
    const SVector3 direction = m_camera.GetForward();
    if (m_bAimValid && !Differs(m_camera.position, m_aimPosition) && !Differs(direction, m_aimDirection))
    {
        return;
    }
    m_bAimValid = true;
    m_aimPosition = m_camera.position;
    m_aimDirection = direction;
    const SSceneHit hit = m_upScene->Inspect({m_camera.position, direction});
    if (hit.seen)
    {
        m_strAim = NamePlacement(*hit.seen);
    }
    else if (hit.ground)
    {
        m_strAim = std::format("Terrain at height {:.1f}", hit.ground->flZ);
    }
    else
    {
        m_strAim.clear();
    }
}

std::string CLevelPanel::NamePlacement(std::size_t uPlacement) const
{
    const SLevel& level = m_upScene->GetLevel();
    const SLevelPlacement& placement = level.vecPlacements[uPlacement];
    const std::string& strModel = level.vecModels[placement.uModel].strName;
    if (m_pStructure == nullptr || placement.uPlacement >= m_pStructure->vecPlacements.size())
    {
        return strModel;
    }
    const toolkit::SLevelPlacement& named = m_pStructure->vecPlacements[placement.uPlacement];
    std::string strText = named.bNamed ? named.strName : "Unnamed placement of " + strModel;
    if (!named.strClass.empty())
    {
        strText += std::format("  [{}]", named.strClass);
    }
    return strText;
}

void CLevelPanel::DrawCrosshair(const ImVec2& min, const ImVec2& size)
{
    UpdateAim();
    ImDrawList* pDrawList = ImGui::GetWindowDrawList();
    const ImVec2 center(std::floor(min.x + size.x / 2.0F), std::floor(min.y + size.y / 2.0F));
    const ImU32 uShadow = ImGui::GetColorU32(ImVec4(0.0F, 0.0F, 0.0F, 0.6F));
    const ImU32 uColor = ImGui::GetColorU32(m_strAim.empty() ? palette::TEXT_MUTED : palette::AMBER);
    for (const auto& [flThickness, uLineColor] : {std::pair{3.0F, uShadow}, std::pair{1.0F, uColor}})
    {
        pDrawList->AddLine(ImVec2(center.x - CROSSHAIR_SIZE, center.y),
                           ImVec2(center.x + CROSSHAIR_SIZE + 1.0F, center.y), uLineColor, flThickness);
        pDrawList->AddLine(ImVec2(center.x, center.y - CROSSHAIR_SIZE),
                           ImVec2(center.x, center.y + CROSSHAIR_SIZE + 1.0F), uLineColor, flThickness);
    }
    if (m_strAim.empty())
    {
        return;
    }
    // The name below the crosshair, on a dark ground.
    const ImVec2 textSize = ImGui::CalcTextSize(m_strAim.c_str());
    const float flPadding = ImGui::GetFontSize() * 0.3F;
    const ImVec2 textMin(std::floor(center.x - textSize.x / 2.0F), center.y + CROSSHAIR_SIZE * 2.0F);
    pDrawList->AddRectFilled(ImVec2(textMin.x - flPadding, textMin.y - flPadding),
                             ImVec2(textMin.x + textSize.x + flPadding, textMin.y + textSize.y + flPadding),
                             ImGui::GetColorU32(ImVec4(0.0F, 0.0F, 0.0F, 0.55F)), flPadding);
    pDrawList->AddText(textMin, ImGui::GetColorU32(palette::TEXT_BRIGHT), m_strAim.c_str());
}

void CLevelPanel::DrawView()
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
    ImGui::InvisibleButton("view", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    MoveCamera();
    m_flTime += ImGui::GetIO().DeltaTime;

    // In pixels of the screen, which may be more than units of Dear ImGui.
    const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
    if (m_framebuffer.Resize(static_cast<int>(size.x * scale.x), static_cast<int>(size.y * scale.y)))
    {
        m_framebuffer.Bind();
        RenderScene();
        CFramebuffer::BindWindow();
        // The rows of OpenGL run upwards.
        ImGui::GetWindowDrawList()->AddImage(TextureRef(m_framebuffer.GetColorTexture()), min,
                                             ImVec2(min.x + size.x, min.y + size.y), ImVec2(0.0F, 1.0F),
                                             ImVec2(1.0F, 0.0F));
        DrawCrosshair(min, size);
    }
    ImGui::TextColored(palette::TEXT_DISABLED,
                       "Drag to turn, W A S D fly, Q E down and up, Shift faster, mouse wheel forward");
}

void CLevelPanel::MoveCamera()
{
    const ImGuiIO& io = ImGui::GetIO();
    const bool bDragging = ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0F) ||
                                                     ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0F));
    if (bDragging)
    {
        m_camera.Turn(-io.MouseDelta.x * MOUSE_SENSITIVITY, -io.MouseDelta.y * MOUSE_SENSITIVITY);
    }
    // The keys fly only while the mouse is over the view, so that they still
    // type into the other panels.
    if (!(ImGui::IsItemHovered() || ImGui::IsItemActive()) || io.WantTextInput)
    {
        return;
    }
    const bool bFast = io.KeyShift;
    const float flForward = KeyValue(ImGuiKey_W) - KeyValue(ImGuiKey_S);
    const float flRight = KeyValue(ImGuiKey_D) - KeyValue(ImGuiKey_A);
    const float flUp = KeyValue(ImGuiKey_E) - KeyValue(ImGuiKey_Q);
    if (flForward != 0.0F || flRight != 0.0F || flUp != 0.0F)
    {
        m_camera.Fly(flForward, flRight, flUp, io.DeltaTime, bFast);
    }
    if (io.MouseWheel != 0.0F)
    {
        m_camera.Fly(io.MouseWheel, 0.0F, 0.0F, WHEEL_SECONDS, bFast);
    }
}

void CLevelPanel::RenderScene() const
{
    m_upScene->Render(m_camera, m_framebuffer.GetWidth(), m_framebuffer.GetHeight(), m_flTime);
    // Dear ImGui draws the panels filled and without depth.
    gl::PolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    gl::Disable(GL_DEPTH_TEST);
}

} // namespace amber::explorer
