/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    view_choices.hpp
 * Purpose: The choices of how a level is shown, for the Level panel of the
 *          explorer and the debug bar of Amber Render.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/view_settings.hpp"

namespace amber::ui
{

// Each draws its radio buttons in one line, without a name before them, and
// returns true if it changed the settings. What the level cannot show is
// disabled, and what it shows instead is marked.
bool DrawStyleChoice(SViewSettings& settings, const SViewAbilities& abilities);
bool DrawTerrainChoice(SViewSettings& settings, const SViewAbilities& abilities);
bool DrawBoundsChoice(SViewSettings& settings);

} // namespace amber::ui
