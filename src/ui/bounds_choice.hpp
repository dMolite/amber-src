/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    bounds_choice.hpp
 * Purpose: The choice of the bounds drawn around the objects, for the Level
 *          panel of the explorer and the debug overlay of Amber Render.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "render/world_renderer.hpp"

namespace amber::ui
{

// "Bounds" and the radio buttons Off, Box and Hull in one line. Returns true
// if eView changed.
bool DrawBoundsChoice(EBoxView& eView);

} // namespace amber::ui
