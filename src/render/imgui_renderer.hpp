/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    imgui_renderer.hpp
 * Purpose: The drawing side of Dear ImGui: starts its OpenGL backend, draws
 *          the finished frame and turns textures and framebuffers into
 *          pictures for Dear ImGui. The context, the SDL side and the theme
 *          stay in ui/imgui_layer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <imgui.h>

namespace amber
{

class CFramebuffer;
class CTexture;

// Needs the context of Dear ImGui and the current OpenGL context. Returns
// false and logs the reason.
bool StartImGuiRenderer();

// Safe to call repeatedly and after a failed start. Must happen before the
// context of Dear ImGui and the OpenGL context go away.
void StopImGuiRenderer();

// Before ImGui::NewFrame.
void BeginImGuiRendererFrame();

// After ImGui::Render: draws the frame over what the window holds.
void DrawImGuiFrame();

// The picture of texture or of the color of framebuffer for ImGui::Image and
// the draw lists. 0 while they are empty.
ImTextureID ToImGuiTexture(const CTexture& texture);
ImTextureID ToImGuiTexture(const CFramebuffer& framebuffer);

} // namespace amber
