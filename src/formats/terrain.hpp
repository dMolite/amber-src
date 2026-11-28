/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain.hpp
 * Purpose: Reads a terrain file (.wtd): the header and the quadtree with the
 *          packed values of its nodes. How heights follow from the values is
 *          only partly known.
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

// One of the three signed values of a node.
struct STerrainValue
{
    std::uint32_t uMagnitude;
    // The lowest bit of the stored value. Also kept for the magnitude 0.
    bool bNegative;
    // A set flag keeps the magnitude at or below the maximum of the node. Our
    // interpretation: it also adds to the height the value stands for.
    bool bFlag;
};

// A node of the tree which has four children.
struct STerrainNode
{
    STerrainSquare square;
    // Width in bits of each of the four stored fields.
    std::uint32_t uWidth;
    // The largest magnitude among the flagged values of this node and of nodes
    // below it. It has uWidth - 1 bits.
    std::uint32_t uMaximum;
    // Our interpretation: they belong to the middle of the lower edge, the
    // centre and the middle of the left edge of the square.
    std::array<STerrainValue, 3> values;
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
    // The third number of the header. Its meaning is not known; times the height
    // step it lies within the heights of its level.
    std::uint32_t uThirdNumber = 0;
    // The divided nodes and the squares of the leaves, both in file order.
    std::vector<STerrainNode> vecNodes;
    std::vector<STerrainSquare> vecLeaves;
};

// Parses the content of a terrain file. Returns nothing and a reason in strError
// for damaged data.
std::optional<STerrain> ParseTerrain(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
