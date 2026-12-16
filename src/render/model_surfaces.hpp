/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    model_surfaces.hpp
 * Purpose: How the parts of a level model look in the scene renderer: the
 *          color and texture of their material slots.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/scene_renderer.hpp"
#include "render/texture_cache.hpp"
#include "world/level.hpp"

#include <vector>

namespace amber
{

// One surface per part of model, for CSceneRenderer::AddModel: the color of
// its material slot with the texture from textures, grey without a material.
// Slots that name a texture which cannot be shown are counted in textures.
std::vector<SSurface> MakeSurfaces(const SLevelModel& model, CTextureCache& textures);

} // namespace amber
