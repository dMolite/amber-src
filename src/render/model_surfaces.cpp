/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    model_surfaces.cpp
 * Purpose: The surfaces of a level model, see model_surfaces.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/model_surfaces.hpp"

namespace amber
{

namespace
{

// Shown for models without a material.
constexpr SVector3 GREY = {128.0F / 255.0F, 128.0F / 255.0F, 128.0F / 255.0F};

} // namespace

std::vector<SSurface> MakeSurfaces(const SLevelModel& model, CTextureCache& textures)
{
    std::vector<SSurface> vecSurfaces;
    vecSurfaces.reserve(model.mesh.vecParts.size());
    for (const SMeshPart& part : model.mesh.vecParts)
    {
        SSurface surface = {GREY, NO_TEXTURE};
        if (part.uMaterialSlot < model.vecSlots.size())
        {
            const SLevelSlot& slot = model.vecSlots[part.uMaterialSlot];
            surface.color = slot.color;
            if (slot.uTextureId)
            {
                surface.uTexture = textures.Find(*slot.uTextureId).value_or(NO_TEXTURE);
            }
            if (slot.bNamesTexture && surface.uTexture == NO_TEXTURE)
            {
                textures.CountMissing();
            }
        }
        vecSurfaces.push_back(surface);
    }
    return vecSurfaces;
}

} // namespace amber
