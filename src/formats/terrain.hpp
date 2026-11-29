/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain.hpp
 * Purpose: Reads a terrain file (.wtd): the header and the quadtree with the
 *          packed values of its nodes. The heights which follow from them are
 *          computed by the viewer.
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
    // As many bits as the width of the node.
    std::uint32_t uMagnitude;
    // The bit behind the magnitude. Also kept for the magnitude 0.
    bool bNegative;
};

// A node of the tree which has four children.
struct STerrainNode
{
    STerrainSquare square;
    // Width in bits of the magnitudes, at least 1. In the files of the game it is
    // the number of bits of uMaximum.
    std::uint32_t uWidth;
    // The largest magnitude of this node and of all nodes below it. The file
    // leaves out its highest bit, bit uWidth - 1.
    std::uint32_t uMaximum;
    // Our interpretation: they belong to the middle of the lower edge, the
    // centre and the middle of the left edge of the square, in this order.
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
    // The size of a height step, in which the values and the base height count.
    float flHeightStep = 0.0F;
    // Number of different corner points of the leaves, as the header states it.
    std::uint32_t uCornerCount = 0;
    // The third number of the header: in height steps, the height from which the
    // heights of all points start.
    std::uint32_t uBaseHeight = 0;
    // The divided nodes and the squares of the leaves, both in file order.
    std::vector<STerrainNode> vecNodes;
    std::vector<STerrainSquare> vecLeaves;
};

// Parses the content of a terrain file. Returns nothing and a reason in strError
// for damaged data.
std::optional<STerrain> ParseTerrain(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
