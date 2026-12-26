/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_triggers.cpp
 * Purpose: The loudspeakers at the triggers, see sound_triggers.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "ui/sound_triggers.hpp"

#include "core/log.hpp"
#include "render/imgui_renderer.hpp"
#include "toolkit/files.hpp"
#include "toolkit/level_structure.hpp"
#include "toolkit/level_triggers.hpp"
#include "ui/theme.hpp"
#include "ui/view_marker.hpp"
#include "world/world.hpp"

#include <cmath>
#include <filesystem>

namespace amber::ui
{

namespace
{

constexpr const char* SOUND_PICTURE = "resources/sound.png";

void DrawSoundTooltip(const toolkit::SLevelTrigger& trigger, const toolkit::SLevelStructure* pStructure)
{
    if (!ImGui::BeginTooltip())
    {
        return;
    }
    if (pStructure != nullptr)
    {
        ImGui::TextColored(palette::AMBER, "%s", pStructure->vecPlacements[trigger.uPlacement].strName.c_str());
    }
    for (const toolkit::STriggerSound& sound : trigger.vecSounds)
    {
        ImGui::Text("%s  %08X", sound.strName.c_str(), sound.uSoundId);
    }
    ImGui::TextColored(palette::TEXT_DISABLED, "Click selects the trigger");
    ImGui::EndTooltip();
}

} // namespace

CTexture LoadSoundPicture(const std::string& strBaseDirectory)
{
    CTexture picture;
    std::filesystem::path path = toolkit::PathFromUtf8(strBaseDirectory + SOUND_PICTURE);
    path.make_preferred();
    if (std::string strError; !picture.LoadPng(path, strError))
    {
        LogWarning("No picture for the loudspeakers, they are drawn from lines: {} ({})", toolkit::PathToUtf8(path),
                   strError);
    }
    return picture;
}

std::optional<std::size_t> DrawSoundTriggers(ImDrawList& drawList, const ImVec2& min, const ImVec2& size,
                                             const SSoundTriggerScene& scene, const ImVec4& color,
                                             const CTexture& picture, bool bPoint)
{
    const ImVec2 mouse = ImGui::GetMousePos();
    const ImTextureID texture = picture.GetWidth() > 0 ? ToImGuiTexture(picture) : 0;
    const toolkit::SLevelTrigger* pPointed = nullptr;
    float flPointedDistance = 0.0F;
    for (const toolkit::SLevelTrigger& trigger : scene.triggers.vecTriggers)
    {
        if (trigger.vecSounds.empty())
        {
            continue;
        }
        const std::optional<SViewCircle> circle =
            scene.world.ProjectPlacement(scene.camera, trigger.uPlacement, size.x / size.y);
        if (!circle)
        {
            continue;
        }
        const ImVec2 at(circle->flX, circle->flY);
        const float flHalf = DrawSoundSymbol(drawList, min, size, at, color, texture);
        const ImVec2 screen = ViewToScreen(min, size, at);
        // The nearest of the symbols under the mouse.
        if (bPoint && std::abs(mouse.x - screen.x) <= flHalf && std::abs(mouse.y - screen.y) <= flHalf &&
            (pPointed == nullptr || circle->flDistance < flPointedDistance))
        {
            pPointed = &trigger;
            flPointedDistance = circle->flDistance;
        }
    }
    if (pPointed == nullptr)
    {
        return std::nullopt;
    }
    // No names while the camera is turned.
    if (!ImGui::IsAnyItemActive())
    {
        DrawSoundTooltip(*pPointed, scene.pStructure);
    }
    return pPointed->uPlacement;
}

} // namespace amber::ui
