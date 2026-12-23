/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    view_settings_test.cpp
 * Purpose: Tests for the settings of the view that keys step through.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/view_settings.hpp"

#include <doctest/doctest.h>

#include <string>

TEST_CASE("the terrain and the boxes step through all their views")
{
    using amber::EBoxView;
    using amber::ETerrainView;
    CHECK(amber::NextTerrainView(ETerrainView::OFF) == ETerrainView::SURFACE);
    CHECK(amber::NextTerrainView(ETerrainView::SURFACE) == ETerrainView::GRID);
    CHECK(amber::NextTerrainView(ETerrainView::GRID) == ETerrainView::OFF);
    CHECK(amber::NextBoxView(EBoxView::OFF) == EBoxView::COMPUTED);
    CHECK(amber::NextBoxView(EBoxView::COMPUTED) == EBoxView::HULL);
    CHECK(amber::NextBoxView(EBoxView::HULL) == EBoxView::OFF);
}

TEST_CASE("fog and sky go off together if one of them is on")
{
    amber::SViewSettings settings;
    settings.bSky = false;
    settings.ToggleAtmosphere();
    CHECK_FALSE(settings.bFog);
    CHECK_FALSE(settings.bSky);
    settings.ToggleAtmosphere();
    CHECK(settings.bFog);
    CHECK(settings.bSky);
}

TEST_CASE("what a level cannot show is replaced")
{
    using amber::ETerrainView;
    amber::SViewSettings settings;
    settings.eTerrainView = ETerrainView::SURFACE;
    CHECK(amber::LimitView(settings, {}) == settings);
    CHECK(amber::LimitView(settings, {.bTextures = false}).eStyle == amber::ERenderStyle::FLAT);
    CHECK(amber::LimitView(settings, {.bSurface = false}).eTerrainView == ETerrainView::GRID);
    CHECK(amber::LimitView(settings, {.bTerrain = false, .bSurface = false}).eTerrainView == ETerrainView::OFF);
    settings.eTerrainView = ETerrainView::OFF;
    CHECK(amber::LimitView(settings, {.bSurface = false}).eTerrainView == ETerrainView::OFF);
}

TEST_CASE("the key for the style switches between textures and colors")
{
    using amber::ERenderStyle;
    CHECK(amber::NextStyle(ERenderStyle::TEXTURED) == ERenderStyle::COLORS);
    CHECK(amber::NextStyle(ERenderStyle::COLORS) == ERenderStyle::TEXTURED);
    CHECK(amber::NextStyle(ERenderStyle::FLAT) == ERenderStyle::TEXTURED);
    CHECK(std::string(amber::GetStyleName(ERenderStyle::FLAT)) == "flat");
    CHECK(std::string(amber::GetStyleName(ERenderStyle::TEXTURED)) == "textured");
    CHECK(std::string(amber::GetStyleName(ERenderStyle::COLORS)) == "colors");
}

TEST_CASE("the wireframe shows the grid of the terrain while the terrain is on")
{
    using amber::ETerrainView;
    amber::SViewSettings settings;
    settings.eTerrainView = ETerrainView::SURFACE;
    CHECK_FALSE(settings.IsGridShown());
    settings.bWireframe = true;
    CHECK(settings.IsGridShown());
    settings.eTerrainView = ETerrainView::OFF;
    CHECK_FALSE(settings.IsGridShown());
    // The grid alone needs no wireframe.
    settings.bWireframe = false;
    settings.eTerrainView = ETerrainView::GRID;
    CHECK(settings.IsGridShown());
}
