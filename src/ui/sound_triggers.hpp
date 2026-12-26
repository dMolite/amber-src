/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_triggers.hpp
 * Purpose: The loudspeakers at the triggers that play sounds, in the views of
 *          a level of the engine and the explorer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/texture.hpp"

#include <cstddef>
#include <imgui.h>
#include <optional>
#include <string>

namespace amber
{

class CWorld;
struct SFlyCamera;

namespace toolkit
{
struct SLevelStructure;
struct SLevelTriggers;
} // namespace toolkit

namespace ui
{

// Loads the picture of the loudspeaker from the folder resources in
// strBaseDirectory, which ends with a separator. Without it the texture is
// empty, the reason is logged, and the loudspeakers are drawn from lines.
CTexture LoadSoundPicture(const std::string& strBaseDirectory);

// What the loudspeakers belong to.
struct SSoundTriggerScene
{
    const CWorld& world;
    const toolkit::SLevelTriggers& triggers;
    // For the names of the triggers; may be nullptr.
    const toolkit::SLevelStructure* pStructure = nullptr;
    const SFlyCamera& camera;
};

// A loudspeaker at each trigger with sounds in the view at min of size. With
// bPoint the nearest one under the mouse names its trigger and sounds in a
// tooltip and is returned, as a position in SLevelStructure::vecPlacements.
std::optional<std::size_t> DrawSoundTriggers(ImDrawList& drawList, const ImVec2& min, const ImVec2& size,
                                             const SSoundTriggerScene& scene, const ImVec4& color,
                                             const CTexture& picture, bool bPoint);

} // namespace ui

} // namespace amber
