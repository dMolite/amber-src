/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    imgui_frames.hpp
 * Purpose: Frames of Dear ImGui without a window, to test what draws into them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <imgui.h>

#include <string>

namespace amber::tests
{

// The context of Dear ImGui while it lives; nothing reaches a screen, a file or
// the clipboard of the system. One at a time.
class CImGuiFrames
{
public:
    explicit CImGuiFrames(const ImVec2& size)
    {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = size;
        io.DeltaTime = 1.0F / 60.0F;
        // Takes the place of a renderer that uploads the glyphs.
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        // The clipboard of the system stays as it is.
        ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
        platform.Platform_ClipboardUserData = &m_strClipboard;
        platform.Platform_GetClipboardTextFn = [](ImGuiContext*) -> const char*
        { return static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData)->c_str(); };
        platform.Platform_SetClipboardTextFn = [](ImGuiContext*, const char* szText)
        { *static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData) = szText; };
    }
    ~CImGuiFrames()
    {
        // No renderer owns the textures; Dear ImGui expects them released.
        for (ImTextureData* pTexture : ImGui::GetPlatformIO().Textures)
        {
            pTexture->SetStatus(ImTextureStatus_Destroyed);
        }
        ImGui::DestroyContext();
    }

    CImGuiFrames(const CImGuiFrames&) = delete;
    CImGuiFrames& operator=(const CImGuiFrames&) = delete;
    CImGuiFrames(CImGuiFrames&&) = delete;
    CImGuiFrames& operator=(CImGuiFrames&&) = delete;

    const std::string& GetClipboard() const
    {
        return m_strClipboard;
    }

private:
    std::string m_strClipboard;
};

} // namespace amber::tests
