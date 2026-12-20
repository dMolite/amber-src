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
#include "render/imgui_renderer.hpp"
#include "toolkit/files.hpp"
#include "ui/bounds_choice.hpp"
#include "ui/theme.hpp"
#include "ui/view_marker.hpp"
#include "widgets.hpp"

#include <imgui.h>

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

// How far the mouse may move between press and release of a click, in units
// of Dear ImGui; more turns the camera instead.
constexpr float CLICK_DISTANCE = 4.0F;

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
    m_bKeepCamera = bSameLevel && (m_upWorldRenderer != nullptr || m_bKeepCamera);
    m_pContainer = pContainer;
    m_strPath = pContainer != nullptr ? strPath : std::string();
    m_strName = toolkit::PathToUtf8(toolkit::PathFromUtf8(m_strPath).filename());
    m_pTextures = pTextures;
    m_strHint = strHint;
    // The next scene draws with the same renderer, without building its
    // shaders again.
    if (m_upWorldRenderer)
    {
        m_upRenderer = m_upWorldRenderer->TakeRenderer();
    }
    m_upWorldRenderer.reset();
    m_bFailed = false;
    m_bCanceled = false;
    ++m_uGeneration;
}

void CLevelPanel::SetSelectedPlacement(std::optional<std::size_t> uPlacement)
{
    if (uPlacement == m_wanted)
    {
        return;
    }
    m_wanted = uPlacement;
    ApplySelection();
}

void CLevelPanel::ApplySelection()
{
    m_bWantedNotDrawn = false;
    if (!m_upWorldRenderer)
    {
        return;
    }
    const std::optional<std::size_t> shown =
        m_wanted ? m_upWorldRenderer->GetWorld().FindPlacement(*m_wanted) : std::nullopt;
    m_bWantedNotDrawn = m_wanted && !shown;
    m_upWorldRenderer->SetSelected(shown);
    if (shown)
    {
        LogDebug("Level view: highlighting {}", NamePlacement(*shown));
    }
    else if (m_bWantedNotDrawn)
    {
        LogDebug("Level view: placement {} has no model to draw", *m_wanted);
    }
}

void CLevelPanel::FlyToSelection()
{
    if (!m_upWorldRenderer)
    {
        m_bFlyPending = true;
        return;
    }
    const std::optional<SBounds> sphere = m_upWorldRenderer->GetSelectedSphere();
    if (!sphere)
    {
        LogDebug("Level view: nothing drawn to fly to");
        return;
    }
    m_flight.Start(m_camera, FaceSphere(m_camera, *sphere));
    LogDebug("Level view: flying to {}", NamePlacement(*m_upWorldRenderer->GetSelected()));
}

void CLevelPanel::SetStructure(const toolkit::SLevelStructure* pStructure, const toolkit::SLevelTriggers* pTriggers)
{
    m_pStructure = pStructure;
    m_pTriggers = pTriggers;
}

void CLevelPanel::ApplySettings()
{
    if (!m_settings)
    {
        // The first scene tells the defaults, but shows the terrain surface;
        // a scene without textures is flat, but the next one may have them.
        m_settings = SSettings{
            ERenderStyle::TEXTURED, m_upWorldRenderer->IsShowingHidden(), m_upWorldRenderer->IsShowingTriggers(),
            ETerrainView::SURFACE,  m_upWorldRenderer->HasAtmosphere(),   m_upWorldRenderer->HasRelief()};
    }
    // Without textures the scene stays flat.
    if (m_upWorldRenderer->GetStyle() != ERenderStyle::FLAT)
    {
        m_upWorldRenderer->SetStyle(m_settings->eStyle);
    }
    m_upWorldRenderer->SetShowHidden(m_settings->bShowHidden);
    m_upWorldRenderer->SetShowTriggers(m_settings->bShowTriggers);
    ETerrainView eView = m_settings->eTerrainView;
    if (eView == ETerrainView::SURFACE && !m_upWorldRenderer->GetWorld().HasSurface())
    {
        eView = ETerrainView::GRID;
    }
    m_upWorldRenderer->SetTerrainView(eView);
    m_upWorldRenderer->SetAtmosphere(m_settings->bAtmosphere);
    m_upWorldRenderer->SetRelief(m_settings->bRelief);
    m_upWorldRenderer->SetBoxView(m_settings->eBoxView);
    m_upWorldRenderer->SetColors(m_colors);
}

void CLevelPanel::SetColors(const SWorldColors& colors, const ImVec4& linkColor, const ImVec4& soundColor)
{
    m_colors = colors;
    m_linkColor = linkColor;
    m_soundColor = soundColor;
    if (m_upWorldRenderer)
    {
        m_upWorldRenderer->SetColors(colors);
    }
}

void CLevelPanel::Reset()
{
    m_upWorldRenderer.reset();
    m_upRenderer.reset();
    m_framebuffer.Reset();
}

void CLevelPanel::StartLoading(CLoader& loader)
{
    // Shared by the work, the steps on the main thread and the finish.
    auto data = std::make_shared<std::optional<SPreparedWorld>>();
    auto upScene = std::make_shared<std::unique_ptr<CWorldRenderer>>();
    const formats::CContainer* pContainer = m_pContainer;
    const toolkit::SLevelTextures* pTextures = m_pTextures;
    const std::string strPath = m_strPath;
    const std::size_t uGeneration = m_uGeneration;
    const auto Work = [data, pContainer, pTextures, strPath](formats::CProgress& progress)
    {
        progress.BeginStep("Preparing the level view");
        *data = PrepareWorld(*pContainer, strPath, pTextures, &progress);
    };
    const auto Upload = [this, data, upScene](formats::CProgress& progress)
    {
        if (!*upScene)
        {
            if (!*data)
            {
                return true;
            }
            progress.BeginStep("Uploading to the graphics card");
            auto scene = std::make_unique<CWorldRenderer>(std::move(m_upRenderer));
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
        m_upWorldRenderer = std::move(*upScene);
        ApplySettings();
        ApplySelection();
        if (!m_bKeepCamera)
        {
            m_camera = m_upWorldRenderer->GetWorld().GetStartCamera("");
        }
        m_flight.Stop();
        if (m_bFlyPending)
        {
            m_bFlyPending = false;
            if (const std::optional<SBounds> sphere = m_upWorldRenderer->GetSelectedSphere())
            {
                m_camera = FaceSphere(m_camera, *sphere);
            }
        }
        LogDebug("Level view: {} of {} placements shown", m_upWorldRenderer->GetShownPlacements(),
                 m_upWorldRenderer->GetWorld().GetLevel().vecPlacements.size());
    };
    m_bLoading = loader.Start(m_strName + " (level view)", 2, Work, Finish, Upload);
}

std::optional<SViewSelection> CLevelPanel::Draw(const char* szName, bool* pOpen, CLoader& loader)
{
    std::optional<SViewSelection> clicked;
    if (ImGui::Begin(szName, pOpen, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        if (m_pContainer == nullptr)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "%s", m_strHint.empty() ? "No file open" : m_strHint.c_str());
        }
        else if (m_bFailed)
        {
            ImGui::TextColored(ui::palette::RUST_LIGHT, "The level cannot be shown, see the Log panel");
        }
        else if (m_bCanceled)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "Loading the level view was canceled");
            if (ImGui::Button("Load Again"))
            {
                m_bCanceled = false;
            }
        }
        else if (!m_upWorldRenderer)
        {
            ImGui::TextColored(ui::palette::TEXT_MUTED, "Loading the level ...");
            if (!m_bLoading && !loader.IsBusy())
            {
                StartLoading(loader);
            }
        }
        else
        {
            DrawHeader();
            DrawToolbar();
            clicked = DrawView();
        }
    }
    ImGui::End();
    return clicked;
}

// The name of the level and how much of it is shown.
void CLevelPanel::DrawHeader() const
{
    ImGui::TextColored(ui::palette::AMBER, "%s", m_strName.c_str());
    ImGui::SameLine();
    const SLevel& level = m_upWorldRenderer->GetWorld().GetLevel();
    ImGui::TextColored(ui::palette::TEXT_MUTED, "  %zu of %zu placements shown, %zu models",
                       m_upWorldRenderer->GetShownPlacements(), level.vecPlacements.size(), level.vecModels.size());
    if (m_pTextures == nullptr || !m_pTextures->finder)
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "  no textures");
    }
    if (const auto selected = m_upWorldRenderer->GetSelected())
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_MUTED, "  Selected:");
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::AMBER, "%s", NamePlacement(*selected).c_str());
        if (!m_upWorldRenderer->GetWorld().IsShown(*selected, m_upWorldRenderer->GetShown()))
        {
            ImGui::SameLine();
            ImGui::TextColored(ui::palette::TEXT_DISABLED, "%s",
                               level.vecPlacements[*selected].bTrigger ? "  trigger, T shows it"
                                                                       : "  hidden, H shows it");
        }
    }
    else if (m_bWantedNotDrawn && m_wanted)
    {
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_MUTED, "  Selected:");
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::AMBER, "%s", NameStructurePlacement(*m_wanted, "placement").c_str());
        ImGui::SameLine();
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "  not drawn, it has no model");
    }
}

void CLevelPanel::DrawToolbar()
{
    const bool bTextures = m_pTextures != nullptr && m_pTextures->finder;
    SSettings& settings = *m_settings;
    CToolbarRow row;
    row.BeginGroup("style");
    int iStyle = static_cast<int>(m_upWorldRenderer->GetStyle());
    ImGui::BeginDisabled(!bTextures);
    ImGui::RadioButton("Textured", &iStyle, static_cast<int>(ERenderStyle::TEXTURED));
    ImGui::SetItemTooltip(bTextures ? "Textures and colors of the materials" : "The level has no textures");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::RadioButton("Flat", &iStyle, static_cast<int>(ERenderStyle::FLAT));
    ImGui::SetItemTooltip("One color, every triangle evenly lit");
    if (iStyle != static_cast<int>(m_upWorldRenderer->GetStyle()))
    {
        settings.eStyle = static_cast<ERenderStyle>(iStyle);
        m_upWorldRenderer->SetStyle(settings.eStyle);
        LogDebug("Level view: {}", settings.eStyle == ERenderStyle::FLAT ? "flat" : "textured");
    }
    row.EndGroup();

    row.BeginGroup("objects");
    bool bShowHidden = settings.bShowHidden;
    if (ToggleButton("Hidden Objects", bShowHidden, ui::palette::TEXT))
    {
        ToggleHidden();
    }
    ImGui::SetItemTooltip("Occluders and other objects the game does not draw, in a helper color (H)");
    ImGui::SameLine();
    bool bShowTriggers = settings.bShowTriggers;
    if (ToggleButton("Triggers", bShowTriggers, ui::palette::TEXT))
    {
        ToggleTriggers();
    }
    ImGui::SetItemTooltip("The volumes of the triggers in a color of their own (T)");
    ImGui::SameLine();
    if (ToggleButton("Sounds", settings.bShowSounds, ui::palette::TEXT))
    {
        LogDebug("Level view: sound symbols {}", settings.bShowSounds ? "shown" : "not shown");
    }
    ImGui::SetItemTooltip("A loudspeaker at each trigger that plays a sound; point at it for the names, click it "
                          "to select the trigger");
    row.EndGroup();

    row.BeginGroup("terrain");
    ImGui::BeginDisabled(!m_upWorldRenderer->GetWorld().HasTerrain());
    ImGui::TextColored(ui::palette::TEXT_MUTED, "Terrain");
    ImGui::SameLine();
    int iTerrain = static_cast<int>(m_upWorldRenderer->GetTerrainView());
    ImGui::RadioButton("Off", &iTerrain, static_cast<int>(ETerrainView::OFF));
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_upWorldRenderer->GetWorld().HasSurface());
    ImGui::RadioButton("Surface", &iTerrain, static_cast<int>(ETerrainView::SURFACE));
    ImGui::SetItemTooltip(m_upWorldRenderer->GetWorld().HasSurface() ? "The ground with the flat objects laid onto it"
                                                                     : "No surface could be built from the terrain");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::RadioButton("Grid", &iTerrain, static_cast<int>(ETerrainView::GRID));
    ImGui::SetItemTooltip("The edges of the terrain cells");
    ImGui::EndDisabled();
    if (iTerrain != static_cast<int>(m_upWorldRenderer->GetTerrainView()))
    {
        settings.eTerrainView = static_cast<ETerrainView>(iTerrain);
        m_upWorldRenderer->SetTerrainView(settings.eTerrainView);
    }
    row.EndGroup();

    row.BeginGroup("light");
    if (ToggleButton("Atmosphere", settings.bAtmosphere, ui::palette::TEXT))
    {
        m_upWorldRenderer->SetAtmosphere(settings.bAtmosphere);
    }
    ImGui::SetItemTooltip("Fog and sky as the level sets them");
    ImGui::SameLine();
    if (ToggleButton("Relief", settings.bRelief, ui::palette::TEXT))
    {
        m_upWorldRenderer->SetRelief(settings.bRelief);
    }
    ImGui::SetItemTooltip("Light textures with a relief by it");
    row.EndGroup();

    row.BeginGroup("bounds");
    if (ui::DrawBoundsChoice(settings.eBoxView))
    {
        m_upWorldRenderer->SetBoxView(settings.eBoxView);
    }
    row.EndGroup();
}

void CLevelPanel::ToggleHidden()
{
    if (!m_settings || !m_upWorldRenderer)
    {
        return;
    }
    m_settings->bShowHidden = !m_settings->bShowHidden;
    m_upWorldRenderer->SetShowHidden(m_settings->bShowHidden);
    LogDebug("Level view: hidden objects {}", m_settings->bShowHidden ? "shown" : "not shown");
}

void CLevelPanel::NextBoxes()
{
    if (!m_settings || !m_upWorldRenderer)
    {
        return;
    }
    m_settings->eBoxView = NextBoxView(m_settings->eBoxView);
    m_upWorldRenderer->SetBoxView(m_settings->eBoxView);
}

void CLevelPanel::ToggleTriggers()
{
    if (!m_settings || !m_upWorldRenderer)
    {
        return;
    }
    m_settings->bShowTriggers = !m_settings->bShowTriggers;
    m_upWorldRenderer->SetShowTriggers(m_settings->bShowTriggers);
    LogDebug("Level view: triggers {}", m_settings->bShowTriggers ? "shown" : "not shown");
}

std::optional<std::size_t> CLevelPanel::Pick(const ImVec2& min, const ImVec2& size)
{
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float flX = (mouse.x - min.x) / size.x * 2.0F - 1.0F;
    const float flY = 1.0F - (mouse.y - min.y) / size.y * 2.0F;
    const SWorldHit hit = m_upWorldRenderer->GetWorld().Inspect(GetViewRay(m_camera, flX, flY, size.x / size.y),
                                                                m_upWorldRenderer->GetShown());
    // An object in front of the surface, else a flat object laid onto it.
    const std::optional<std::size_t> selected = hit.seen ? hit.seen : hit.laid;
    m_upWorldRenderer->SetSelected(selected);
    m_bWantedNotDrawn = false;
    if (!selected)
    {
        LogDebug("Level view: nothing clicked");
        return std::nullopt;
    }
    LogInfo("Level view: clicked {}",
            m_upWorldRenderer->GetWorld().DescribePlacement(*selected, NamePlacement(*selected)));
    return m_upWorldRenderer->GetWorld().GetLevel().vecPlacements[*selected].uPlacement;
}

void CLevelPanel::SelectPointedSound()
{
    // Like a placement chosen elsewhere, so that a trigger that is not shown
    // is named in the header too.
    m_wanted = m_pointedSound;
    ApplySelection();
    if (m_pStructure != nullptr && *m_pointedSound < m_pStructure->vecPlacements.size())
    {
        LogInfo("Level view: clicked the loudspeaker of {}", NameStructurePlacement(*m_pointedSound, "a trigger"));
    }
}

bool CLevelPanel::ClearSelection()
{
    if (!m_upWorldRenderer->GetSelected() && !m_wanted)
    {
        return false;
    }
    m_upWorldRenderer->SetSelected(std::nullopt);
    // So that the cleared selection elsewhere changes nothing here.
    m_wanted.reset();
    m_bWantedNotDrawn = false;
    LogDebug("Level view: selection cleared");
    return true;
}

std::string CLevelPanel::NamePlacement(std::size_t uPlacement) const
{
    const SLevel& level = m_upWorldRenderer->GetWorld().GetLevel();
    const SLevelPlacement& placement = level.vecPlacements[uPlacement];
    return NameStructurePlacement(placement.uPlacement, level.vecModels[placement.uModel].strName);
}

std::string CLevelPanel::NameStructurePlacement(std::size_t uPlacement, const std::string& strModel) const
{
    if (m_pStructure == nullptr || uPlacement >= m_pStructure->vecPlacements.size())
    {
        return strModel;
    }
    const toolkit::SLevelPlacement& named = m_pStructure->vecPlacements[uPlacement];
    std::string strText = named.bNamed ? named.strName : "Unnamed placement of " + strModel;
    if (!named.strClass.empty())
    {
        strText += std::format("  [{}]", named.strClass);
    }
    return strText;
}

std::optional<SViewSelection> CLevelPanel::DrawView()
{
    // One line below the picture tells how to move the camera.
    const float flHintHeight = ImGui::GetTextLineHeightWithSpacing();
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const ImVec2 size(available.x, available.y - flHintHeight);
    if (size.x < 1.0F || size.y < 1.0F)
    {
        return std::nullopt;
    }
    const ImVec2 min = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("view", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    // A click with the left button that did not turn the camera picks.
    const ImGuiIO& io = ImGui::GetIO();
    std::optional<SViewSelection> clicked;
    if (ImGui::IsItemDeactivated() && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
        io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left] < CLICK_DISTANCE * CLICK_DISTANCE)
    {
        // A click on nothing clears the selection, if there is one.
        if (m_pointedSound)
        {
            SelectPointedSound();
            clicked = SViewSelection{m_pointedSound};
        }
        else if (const std::optional<std::size_t> picked = Pick(min, size))
        {
            clicked = SViewSelection{picked};
        }
        else if (ClearSelection())
        {
            clicked = SViewSelection{};
        }
    }
    // Esc works like the other keys of the view, while the mouse is over it.
    if ((ImGui::IsItemHovered() || ImGui::IsItemActive()) && !io.WantTextInput &&
        ImGui::IsKeyPressed(ImGuiKey_Escape, false) && ClearSelection())
    {
        clicked = SViewSelection{};
    }
    MoveCamera();
    m_flight.Update(io.DeltaTime, m_camera);
    m_flTime += io.DeltaTime;

    // In pixels of the screen, which may be more than units of Dear ImGui.
    const ImVec2 scale = io.DisplayFramebufferScale;
    if (m_framebuffer.Resize(static_cast<int>(size.x * scale.x), static_cast<int>(size.y * scale.y)))
    {
        m_framebuffer.Bind();
        RenderScene();
        CFramebuffer::BindWindow();
        // The rows of OpenGL run upwards.
        ImGui::GetWindowDrawList()->AddImage(ImTextureRef(ToImGuiTexture(m_framebuffer)), min,
                                             ImVec2(min.x + size.x, min.y + size.y), ImVec2(0.0F, 1.0F),
                                             ImVec2(1.0F, 0.0F));
        DrawSoundSymbols(min, size);
        DrawTriggerLinks(min, size);
        DrawSelectionMarker(min, size);
    }
    ImGui::TextColored(ui::palette::TEXT_DISABLED,
                       "Click to select, Esc clears it, drag to turn, W A S D fly, Q E down and up, Shift "
                       "faster, mouse wheel forward, H hidden objects, F flies to the selection");
    return clicked;
}

void CLevelPanel::DrawTriggerLinks(const ImVec2& min, const ImVec2& size) const
{
    const std::optional<std::size_t> selected = m_upWorldRenderer->GetSelected();
    if (!selected || m_pTriggers == nullptr)
    {
        return;
    }
    const std::size_t uSelected = m_upWorldRenderer->GetWorld().GetLevel().vecPlacements[*selected].uPlacement;
    for (const SViewLine& line : m_upWorldRenderer->GetWorld().ProjectLinks(
             m_camera, toolkit::FindTriggerLinks(*m_pTriggers, uSelected), size.x / size.y))
    {
        ui::DrawViewLink(*ImGui::GetWindowDrawList(), min, size, {line.flX0, line.flY0}, {line.flX1, line.flY1},
                         m_linkColor);
    }
}

void CLevelPanel::DrawSoundSymbols(const ImVec2& min, const ImVec2& size)
{
    m_pointedSound.reset();
    if (m_pTriggers == nullptr || !m_settings || !m_settings->bShowSounds)
    {
        return;
    }
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImVec2 mouse = ImGui::GetMousePos();
    // Also while the button of the view is held, so that a click finds the
    // loudspeaker under the mouse.
    const bool bHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    const toolkit::SLevelTrigger* pPointed = nullptr;
    float flPointedDistance = 0.0F;
    for (const toolkit::SLevelTrigger& trigger : m_pTriggers->vecTriggers)
    {
        if (trigger.vecSounds.empty())
        {
            continue;
        }
        const std::optional<SViewCircle> circle =
            m_upWorldRenderer->GetWorld().ProjectPlacement(m_camera, trigger.uPlacement, size.x / size.y);
        if (!circle)
        {
            continue;
        }
        const ImVec2 at(circle->flX, circle->flY);
        const float flHalf = ui::DrawSoundSymbol(drawList, min, size, at, m_soundColor, m_soundPicture);
        const ImVec2 screen = ui::ViewToScreen(min, size, at);
        // The nearest of the symbols under the mouse.
        if (bHovered && std::abs(mouse.x - screen.x) <= flHalf && std::abs(mouse.y - screen.y) <= flHalf &&
            (pPointed == nullptr || circle->flDistance < flPointedDistance))
        {
            pPointed = &trigger;
            flPointedDistance = circle->flDistance;
        }
    }
    if (pPointed != nullptr)
    {
        m_pointedSound = pPointed->uPlacement;
    }
    // No names while the camera is turned.
    if (pPointed != nullptr && !ImGui::IsAnyItemActive() && ImGui::BeginTooltip())
    {
        if (m_pStructure != nullptr)
        {
            ImGui::TextColored(ui::palette::AMBER, "%s",
                               m_pStructure->vecPlacements[pPointed->uPlacement].strName.c_str());
        }
        for (const toolkit::STriggerSound& sound : pPointed->vecSounds)
        {
            ImGui::Text("%s  %08X", sound.strName.c_str(), sound.uSoundId);
        }
        ImGui::TextColored(ui::palette::TEXT_DISABLED, "Click selects the trigger");
        ImGui::EndTooltip();
    }
}

void CLevelPanel::DrawSelectionMarker(const ImVec2& min, const ImVec2& size) const
{
    const std::optional<SBounds> sphere = m_upWorldRenderer->GetSelectedSphere();
    if (!sphere)
    {
        return;
    }
    const SViewCircle circle = ProjectSphere(m_camera, sphere->center, sphere->flRadius, size.x / size.y);
    const std::string strDistance = std::format("{:.0f} m", circle.flDistance);
    ui::DrawViewMarker(
        *ImGui::GetWindowDrawList(), min, size,
        {circle.flX, circle.flY, circle.flRadius, circle.flDistance, circle.bInFront, strDistance.c_str()});
}

void CLevelPanel::SetCameraSettings(float flMouseFactor, bool bInvertY, float flFlySpeed, float flVerticalFov)
{
    m_flMouseFactor = flMouseFactor;
    m_bInvertY = bInvertY;
    m_flFlySpeed = flFlySpeed;
    m_flVerticalFov = flVerticalFov;
}

void CLevelPanel::MoveCamera()
{
    const ImGuiIO& io = ImGui::GetIO();
    // Also for a camera put at the start or to a flight's target.
    m_camera.flMoveSpeed = m_flFlySpeed;
    m_camera.flVerticalFov = m_flVerticalFov;
    const bool bDragging = ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0F) ||
                                                     ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0F));
    if (bDragging)
    {
        // The user takes over from a flight.
        m_flight.Stop();
        const float flStep = MOUSE_SENSITIVITY * m_flMouseFactor;
        m_camera.Turn(-io.MouseDelta.x * flStep, (m_bInvertY ? io.MouseDelta.y : -io.MouseDelta.y) * flStep);
    }
    // The keys fly only while the mouse is over the view, so that they still
    // type into the other panels.
    if (!(ImGui::IsItemHovered() || ImGui::IsItemActive()) || io.WantTextInput)
    {
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_H, false))
    {
        ToggleHidden();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_T, false))
    {
        ToggleTriggers();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F, false))
    {
        FlyToSelection();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_X, false))
    {
        NextBoxes();
    }
    const bool bFast = io.KeyShift;
    const float flForward = KeyValue(ImGuiKey_W) - KeyValue(ImGuiKey_S);
    const float flRight = KeyValue(ImGuiKey_D) - KeyValue(ImGuiKey_A);
    const float flUp = KeyValue(ImGuiKey_E) - KeyValue(ImGuiKey_Q);
    if (flForward != 0.0F || flRight != 0.0F || flUp != 0.0F || io.MouseWheel != 0.0F)
    {
        m_flight.Stop();
    }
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
    m_upWorldRenderer->Render(m_camera, m_framebuffer.GetWidth(), m_framebuffer.GetHeight(), m_flTime);
}

} // namespace amber::explorer
