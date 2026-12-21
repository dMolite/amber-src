/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_object.hpp
 * Purpose: A flat terrain object inside the one model of all of them, see
 *          BuildTerrainObjects in world.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "world/mesh_data.hpp"

#include <cstddef>

namespace amber
{

struct STerrainObject
{
    // Position in SLevel::vecPlacements.
    std::size_t uPlacement;
    // Its parts in the mesh of the model.
    std::size_t uFirstPart;
    std::size_t uPartCount;
    // The box around it in world coordinates.
    SBox box;
};

} // namespace amber
