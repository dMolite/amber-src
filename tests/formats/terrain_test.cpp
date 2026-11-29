/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_test.cpp
 * Purpose: Tests of the terrain parser with synthetic data.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/terrain.hpp"

#include <doctest/doctest.h>

#include <bit>
#include <string>
#include <vector>

namespace
{

// Bits of a terrain file in the order of the stream.
struct SBits
{
    std::vector<bool> vecBits;

    void Append(std::uint32_t uValue, std::uint32_t uWidth)
    {
        for (std::uint32_t i = uWidth; i > 0; --i)
        {
            vecBits.push_back((uValue >> (i - 1) & 1U) != 0);
        }
    }

    // A header value, whose bytes lie in little-endian order.
    void AppendValue(std::uint32_t uValue)
    {
        for (std::uint32_t uByte = 0; uByte < 4; ++uByte)
        {
            Append(uValue >> (uByte * 8) & 0xFFU, 8);
        }
    }

    // The file: 32 bit little-endian words, filled from their highest bit.
    std::vector<std::uint8_t> ToFile() const
    {
        std::vector<std::uint8_t> vecData;
        for (std::size_t uFirst = 0; uFirst < vecBits.size(); uFirst += 32)
        {
            std::uint32_t uWord = 0;
            for (std::size_t i = 0; i < 32; ++i)
            {
                uWord = uWord << 1U | (uFirst + i < vecBits.size() && vecBits[uFirst + i] ? 1U : 0U);
            }
            for (std::uint32_t uByte = 0; uByte < 4; ++uByte)
            {
                vecData.push_back(static_cast<std::uint8_t>(uWord >> (uByte * 8)));
            }
        }
        return vecData;
    }
};

struct SOptions
{
    std::uint32_t uVersion = 1001;
    std::uint32_t uNodeCount = 9;
    std::uint32_t uGridSize = 4;
    // Added to the length of the root.
    std::uint32_t uExtraLength = 0;
};

// A divided node: flag, length, narrowing, values and then the children.
void AppendNode(SBits& bits, std::uint32_t uLengthBits, std::uint32_t uNarrower, std::uint32_t uWidth,
                std::uint32_t uFirstValue, const std::vector<bool>& vecChildren, std::uint32_t uExtraLength = 0)
{
    const auto uLength = static_cast<std::uint32_t>(1 + uLengthBits + uNarrower + 1 + 4 * uWidth + 2 +
                                                    vecChildren.size() + uExtraLength);
    bits.Append(1, 1);
    bits.Append(uLength, uLengthBits);
    bits.Append(0, uNarrower);
    bits.Append(1, 1);
    bits.Append(uFirstValue, uWidth);
    bits.Append(uFirstValue + 1, uWidth);
    bits.Append(1, 1);
    bits.Append(uFirstValue + 2, uWidth);
    bits.Append(0, 1);
    bits.Append(uFirstValue + 3, uWidth);
    for (const bool bBit : vecChildren)
    {
        bits.vecBits.push_back(bBit);
    }
}

// A grid of 4 steps: the root, whose second child is divided into four leaves.
std::vector<std::uint8_t> MakeTerrain(const SOptions& options = {})
{
    SBits bits;
    bits.Append(options.uVersion, 16);
    bits.Append(options.uNodeCount, 32);
    bits.Append(14, 32);
    bits.Append(77, 32);
    const auto Float = [](float flValue) { return std::bit_cast<std::uint32_t>(flValue); };
    const std::uint32_t uValues[19] = {0,
                                       0,
                                       options.uGridSize,
                                       options.uGridSize,
                                       Float(-8.0F),
                                       Float(16.0F),
                                       Float(32.0F),
                                       Float(32.0F),
                                       0,
                                       0,
                                       0,
                                       0,
                                       0,
                                       0,
                                       0,
                                       0,
                                       0,
                                       Float(0.5F),
                                       0};
    for (const std::uint32_t uValue : uValues)
    {
        bits.AppendValue(uValue);
    }

    // The child: its length field is as wide as the length of the root needs.
    SBits child;
    constexpr std::uint32_t CHILD_LENGTH_BITS = 8;
    AppendNode(child, CHILD_LENGTH_BITS, 2, 6, 20, {false, false, false, false});
    // Leaf, divided child, leaf, leaf.
    std::vector<bool> vecChildren = {false};
    vecChildren.insert(vecChildren.end(), child.vecBits.begin(), child.vecBits.end());
    vecChildren.insert(vecChildren.end(), {false, false});
    // 30 bits of length, widths count from 30: 22 bits narrower gives 8.
    AppendNode(bits, 30, 22, 8, 100, vecChildren, options.uExtraLength);
    return bits.ToFile();
}

std::string ErrorOf(const std::vector<std::uint8_t>& vecData)
{
    std::string strError;
    return amber::formats::ParseTerrain(vecData, strError) ? "" : strError;
}

} // namespace

TEST_CASE("terrain delivers the area, the nodes and the cells")
{
    std::string strError;
    const auto terrain = amber::formats::ParseTerrain(MakeTerrain(), strError);
    INFO(strError);
    REQUIRE(terrain.has_value());
    CHECK(terrain->uGridSize == 4);
    CHECK(terrain->flMinX == -8.0F);
    CHECK(terrain->flMinY == 16.0F);
    CHECK(terrain->flWidth == 32.0F);
    CHECK(terrain->flHeightStep == 0.5F);
    CHECK(terrain->uCornerCount == 14);
    CHECK(terrain->uThirdNumber == 77);

    REQUIRE(terrain->vecNodes.size() == 2);
    const amber::formats::STerrainNode& root = terrain->vecNodes[0];
    CHECK(root.square.uSize == 4);
    CHECK(root.uWidth == 8);
    // The bits are arbitrary numbers: four fields as wide as the node, 100 to
    // 103, with a 1 and a 0 between the last three. The first 7 bits of the first
    // field are the maximum without its highest bit; its last bit starts v1.
    CHECK(root.uMaximum == 128 + 50);
    CHECK(root.values[0].uMagnitude == 50);
    CHECK(root.values[0].bNegative);
    CHECK(root.values[1].uMagnitude == 128 + 51);
    CHECK_FALSE(root.values[1].bNegative);
    CHECK(root.values[2].uMagnitude == 51);
    CHECK(root.values[2].bNegative);
    const amber::formats::STerrainNode& child = terrain->vecNodes[1];
    CHECK(child.uWidth == 6);
    CHECK(child.uMaximum == 32 + 10);
    CHECK(child.values[2].uMagnitude == 11);
    CHECK(child.values[2].bNegative);
    CHECK(child.square.uX == 2);
    CHECK(child.square.uY == 0);
    CHECK(child.square.uSize == 2);

    // The children go around: lower left, lower right, upper right, upper left.
    REQUIRE(terrain->vecLeaves.size() == 7);
    CHECK(terrain->vecLeaves[0].uX == 0);
    CHECK(terrain->vecLeaves[0].uY == 0);
    CHECK(terrain->vecLeaves[3].uX == 3);
    CHECK(terrain->vecLeaves[3].uY == 1);
    CHECK(terrain->vecLeaves[3].uSize == 1);
    CHECK(terrain->vecLeaves[5].uX == 2);
    CHECK(terrain->vecLeaves[5].uY == 2);
    CHECK(terrain->vecLeaves[6].uX == 0);
    CHECK(terrain->vecLeaves[6].uY == 2);
}

TEST_CASE("terrain rejects damaged data")
{
    CHECK(ErrorOf({}) == "the file is too short or its size is not a multiple of 4");
    CHECK(ErrorOf(std::vector<std::uint8_t>(91)) == "the file is too short or its size is not a multiple of 4");
    CHECK(ErrorOf(MakeTerrain({.uVersion = 1000})) == "the file does not start like a terrain file");
    CHECK(ErrorOf(MakeTerrain({.uGridSize = 3})) == "impossible grid size 3");
    CHECK(ErrorOf(MakeTerrain({.uGridSize = 65536})) == "impossible grid size 65536");
    CHECK(ErrorOf(MakeTerrain({.uGridSize = 2})).starts_with("the tree is deeper than its grid"));
    CHECK(ErrorOf(MakeTerrain({.uNodeCount = 8})) == "the tree has 9 nodes, not as many as the header states");
    CHECK(ErrorOf(MakeTerrain({.uExtraLength = 1})).starts_with("the children of a node do not fill it"));
    CHECK(ErrorOf(MakeTerrain({.uExtraLength = 1000})).starts_with("a node has an impossible length"));

    // Every shortened file is refused.
    const std::vector<std::uint8_t> vecData = MakeTerrain();
    for (std::size_t uSize = 0; uSize < vecData.size(); uSize += 4)
    {
        CHECK_FALSE(ErrorOf({vecData.begin(), vecData.begin() + static_cast<std::ptrdiff_t>(uSize)}).empty());
    }
}
