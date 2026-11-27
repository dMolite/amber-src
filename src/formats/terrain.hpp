/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain.hpp
 * Purpose: Reads a terrain file (.wtd): the header and the quadtree with the
 *          packed values of its nodes. How heights follow from the values is
 *          not known yet.
 * Source:  Format derived from our own analysis, see docs/formats/terrain.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

// A square of the terrain in steps of the grid, counted from the corner with the
// lowest x and y.
struct STerrainSquare
{
    std::uint32_t uX;
    std::uint32_t uY;
    std::uint32_t uSize;
};

// A node of the tree which has four children.
struct STerrainNode
{
    STerrainSquare square;
    // Width in bits of the four values.
    std::uint32_t uWidth;
    // v0 to v3. Their meaning is not known yet.
    std::array<std::uint32_t, 4> uValues;
    // The bits a and b. Their meaning is not known yet.
    bool bBitA;
    bool bBitB;
};

struct STerrain
{
    // Steps of the grid along each side.
    std::uint32_t uGridSize = 0;
    // Lowest x and y of the area in world units, and the length of its sides.
    float flMinX = 0.0F;
    float flMinY = 0.0F;
    float flWidth = 0.0F;
    // Probably the size of a height step.
    float flHeightStep = 0.0F;
    // Number of different corner points of the leaves, as the header states it.
    std::uint32_t uCornerCount = 0;
    // The divided nodes and the squares of the leaves, both in file order.
    std::vector<STerrainNode> vecNodes;
    std::vector<STerrainSquare> vecLeaves;
};

// Parses the content of a terrain file. Returns nothing and a reason in strError
// for damaged data.
std::optional<STerrain> ParseTerrain(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
