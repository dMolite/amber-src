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

#include <imgui.h>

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
    ++m_uGeneration;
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
