/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    view_settings.hpp
 * Purpose: What of a level is shown and how. The program keeps these settings
 *          and hands them to every level it opens.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/scene_renderer.hpp"

namespace amber
{

// The name of the style, for the window title and the log.
constexpr const char* GetStyleName(ERenderStyle eStyle)
{
    switch (eStyle)
    {
        case ERenderStyle::FLAT:
            return "flat";
        case ERenderStyle::TEXTURED:
            return "textured";
        case ERenderStyle::COLORS:
            break;
    }
    return "colors";
}

// For a key that switches between textures and colors.
constexpr ERenderStyle NextStyle(ERenderStyle eStyle)
{
    return eStyle == ERenderStyle::TEXTURED ? ERenderStyle::COLORS : ERenderStyle::TEXTURED;
}

// What of the terrain is drawn.
enum class ETerrainView
{
    OFF,
    // The surface, or the grid if none could be built.
    SURFACE,
    // The edges of the cells, on the surface or else flat.
    GRID,
};

// The view after eView, for a key that steps through them.
constexpr ETerrainView NextTerrainView(ETerrainView eView)
{
    switch (eView)
    {
        case ETerrainView::OFF:
            return ETerrainView::SURFACE;
        case ETerrainView::SURFACE:
            return ETerrainView::GRID;
        case ETerrainView::GRID:
            break;
    }
    return ETerrainView::OFF;
}

// Which box is drawn around every shown placement.
enum class EBoxView
{
    OFF,
    // The box around the vertices, along the axes of the model.
    COMPUTED,
    // The body the extra points of the model form: its edges if it is a box,
    // otherwise a small cross at every point.
    HULL,
};

// The same for the boxes.
constexpr EBoxView NextBoxView(EBoxView eView)
{
    switch (eView)
    {
        case EBoxView::OFF:
            return EBoxView::COMPUTED;
        case EBoxView::COMPUTED:
            return EBoxView::HULL;
        case EBoxView::HULL:
            break;
    }
    return EBoxView::OFF;
}

struct SViewSettings
{
    ERenderStyle eStyle = ERenderStyle::TEXTURED;
    ETerrainView eTerrainView = ETerrainView::OFF;
    EBoxView eBoxView = EBoxView::OFF;
    // Objects which are not drawn in the game, other than triggers.
    bool bHidden = false;
    // The volumes of the triggers.
    bool bTriggers = false;
    // As far as the level has them.
    bool bFog = true;
    bool bSky = true;
    // Light textures with a relief by it.
    bool bRelief = true;
    // In a level the edges of the objects on them, and the grid of the terrain
    // while it is shown; of a single model only the edges.
    bool bWireframe = false;

    bool operator==(const SViewSettings&) const = default;

    // True if the edges of the cells of the terrain are drawn.
    constexpr bool IsGridShown() const
    {
        return eTerrainView == ETerrainView::GRID || (bWireframe && eTerrainView == ETerrainView::SURFACE);
    }

    // Fog and sky together: off if one of them is on, else both on.
    void ToggleAtmosphere()
    {
        bFog = bSky = !(bFog || bSky);
    }
};

// What a level can show; a level without textures or terrain lacks them.
struct SViewAbilities
{
    bool bTextures = true;
    bool bTerrain = true;
    bool bSurface = true;
};

// The settings with what the level cannot show replaced: without textures it is
// flat, without a surface the terrain is a grid or, with no terrain at all, off.
constexpr SViewSettings LimitView(SViewSettings settings, const SViewAbilities& abilities)
{
    if (!abilities.bTextures)
    {
        settings.eStyle = ERenderStyle::FLAT;
    }
    if (!abilities.bTerrain)
    {
        settings.eTerrainView = ETerrainView::OFF;
    }
    else if (settings.eTerrainView == ETerrainView::SURFACE && !abilities.bSurface)
    {
        settings.eTerrainView = ETerrainView::GRID;
    }
    return settings;
}

} // namespace amber
