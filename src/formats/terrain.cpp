/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain.cpp
 * Purpose: Reading the bit stream, the header and the tree of a terrain file.
 * Source:  Format derived from our own analysis, see docs/formats/terrain.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/terrain.hpp"

#include "formats/binary_read.hpp"

#include <bit>
#include <cmath>
#include <format>

namespace amber::formats
{

namespace
{

// Positions of the header fields in bits.
constexpr std::size_t VERSION_BIT = 0;
constexpr std::size_t NODE_COUNT_BIT = 16;
constexpr std::size_t CORNER_COUNT_BIT = 48;
constexpr std::size_t THIRD_NUMBER_BIT = 80;
constexpr std::size_t VALUES_BIT = 112;
constexpr std::size_t TREE_BIT = 720;

constexpr std::uint32_t VERSION = 1001;

// Numbers of the values in the list at VALUES_BIT.
constexpr std::size_t GRID_VALUE = 2;
constexpr std::size_t MIN_X_VALUE = 4;
constexpr std::size_t MIN_Y_VALUE = 5;
constexpr std::size_t WIDTH_VALUE = 6;
constexpr std::size_t HEIGHT_STEP_VALUE = 17;

// Width of the length field of the root. The root also counts from this number
// for the width of its values.
constexpr std::uint32_t ROOT_LENGTH_BITS = 30;
// The largest grid of the game has 8192 steps.
constexpr std::uint32_t MAX_GRID_SIZE = 32768;

// The bit stream of the file: 32 bit little-endian words, each read from its
// highest bit.
class CBitReader
{
public:
    explicit CBitReader(std::span<const std::uint8_t> data) : m_data(data)
    {
    }

    std::size_t GetSize() const
    {
        return m_data.size() / 4 * 32;
    }

    // The caller has to make sure that uPosition + uWidth does not exceed the
    // size. uWidth is at most 32.
    std::uint32_t Read(std::size_t uPosition, std::uint32_t uWidth) const
    {
        std::uint32_t uResult = 0;
        for (std::size_t i = uPosition; i < uPosition + uWidth; ++i)
        {
            const std::uint32_t uWord = ReadU32(m_data, i / 32 * 4);
            uResult = uResult << 1U | (uWord >> (31U - static_cast<std::uint32_t>(i % 32)) & 1U);
        }
        return uResult;
    }

private:
    std::span<const std::uint8_t> m_data;
};

// A divided node whose children are being read.
struct SOpenNode
{
    STerrainSquare square;
    // First bit behind the node.
    std::size_t uEnd;
    // Width of the length field of its children.
    std::uint32_t uLengthBits;
    std::uint32_t uWidth;
    std::uint32_t uNextChild;
};

// The quarters of a square go around it.
STerrainSquare ChildSquare(const STerrainSquare& parent, std::uint32_t uChild)
{
    const std::uint32_t uHalf = parent.uSize / 2;
    const std::uint32_t uRight = uChild == 1 || uChild == 2 ? 1 : 0;
    const std::uint32_t uUpper = uChild >= 2 ? 1 : 0;
    return {parent.uX + uRight * uHalf, parent.uY + uUpper * uHalf, uHalf};
}

// One value of the header list. Its four bytes lie in the stream in
// little-endian order.
std::uint32_t ReadHeaderValue(const CBitReader& reader, std::size_t uNumber)
{
    const std::uint32_t uStream = reader.Read(VALUES_BIT + uNumber * 32, 32);
    return (uStream >> 24U) | (uStream >> 8U & 0xFF00U) | (uStream << 8U & 0xFF0000U) | (uStream << 24U);
}

float ReadHeaderFloat(const CBitReader& reader, std::size_t uNumber)
{
    return std::bit_cast<float>(ReadHeaderValue(reader, uNumber));
}

// Reads the tree from TREE_BIT on into terrain.
class CTreeReader
{
public:
    CTreeReader(const CBitReader& reader, STerrain& terrain, std::string& strError)
        : m_reader(reader), m_terrain(terrain), m_strError(strError)
    {
    }

    bool Read()
    {
        const STerrainSquare area = {0, 0, m_terrain.uGridSize};
        if (!ReadNode(area, m_reader.GetSize(), ROOT_LENGTH_BITS, ROOT_LENGTH_BITS))
        {
            return false;
        }
        while (!m_vecOpen.empty())
        {
            SOpenNode& parent = m_vecOpen.back();
            if (parent.uNextChild == 4)
            {
                if (m_uPosition != parent.uEnd)
                {
                    return Fail("the children of a node do not fill it");
                }
                m_vecOpen.pop_back();
                continue;
            }
            const STerrainSquare square = ChildSquare(parent.square, parent.uNextChild++);
            // Reading the child may move the parent in memory.
            const std::size_t uEnd = parent.uEnd;
            const std::uint32_t uLengthBits = parent.uLengthBits;
            const std::uint32_t uWidth = parent.uWidth;
            if (!ReadNode(square, uEnd, uLengthBits, uWidth))
            {
                return false;
            }
        }
        return true;
    }

private:
    bool Fail(const char* szReason)
    {
        m_strError = std::format("{} (bit {})", szReason, m_uPosition);
        return false;
    }

    // Reads a leaf completely, or a divided node up to its children. uLimit is
    // the end of the parent.
    bool ReadNode(const STerrainSquare& square, std::size_t uLimit, std::uint32_t uLengthBits,
                  std::uint32_t uParentWidth)
    {
        const std::size_t uStart = m_uPosition;
        if (uStart >= uLimit)
        {
            return Fail("the tree ends early");
        }
        if (m_reader.Read(uStart, 1) == 0)
        {
            ++m_uPosition;
            m_terrain.vecLeaves.push_back(square);
            return true;
        }
        if (square.uSize < 2)
        {
            return Fail("the tree is deeper than its grid");
        }
        if (uLimit - uStart <= uLengthBits)
        {
            return Fail("the tree ends inside a length");
        }
        const std::size_t uLength = m_reader.Read(uStart + 1, uLengthBits);
        if (uLength <= uLengthBits || uLength > uLimit - uStart)
        {
            return Fail("a node has an impossible length");
        }
        const std::size_t uEnd = uStart + uLength;
        m_uPosition = uStart + 1 + uLengthBits;

        // As many 0 bits as the values are narrower than those of the parent.
        std::uint32_t uNarrower = 0;
        while (m_uPosition < uEnd && m_reader.Read(m_uPosition, 1) == 0)
        {
            ++m_uPosition;
            ++uNarrower;
        }
        if (m_uPosition >= uEnd || uNarrower > uParentWidth)
        {
            return Fail("a node has no value width");
        }
        ++m_uPosition;
        const std::uint32_t uWidth = uParentWidth - uNarrower;
        if (uEnd - m_uPosition < std::size_t{uWidth} * 4 + 2)
        {
            return Fail("the values of a node do not fit");
        }

        STerrainNode node = {square, uWidth, 0, {}};
        // The maximum and the flag of the first value share one field.
        const std::uint32_t uFirst = Take(uWidth);
        node.uMaximum = uFirst >> 1U;
        node.values[0] = TakeValue(uWidth, (uFirst & 1U) != 0);
        const bool bSecondFlag = Take(1) != 0;
        node.values[1] = TakeValue(uWidth, bSecondFlag);
        const bool bThirdFlag = Take(1) != 0;
        node.values[2] = TakeValue(uWidth, bThirdFlag);
        m_terrain.vecNodes.push_back(node);

        const auto uChildLengthBits = static_cast<std::uint32_t>(std::bit_width(uLength));
        m_vecOpen.push_back({square, uEnd, uChildLengthBits, uWidth, 0});
        return true;
    }

    std::uint32_t Take(std::uint32_t uWidth)
    {
        const std::uint32_t uValue = m_reader.Read(m_uPosition, uWidth);
        m_uPosition += uWidth;
        return uValue;
    }

    // A magnitude followed by a sign bit.
    STerrainValue TakeValue(std::uint32_t uWidth, bool bFlag)
    {
        const std::uint32_t uStored = Take(uWidth);
        return {uStored >> 1U, (uStored & 1U) != 0, bFlag};
    }

    const CBitReader& m_reader;
    STerrain& m_terrain;
    std::string& m_strError;
    std::size_t m_uPosition = TREE_BIT;
    std::vector<SOpenNode> m_vecOpen;
};

} // namespace

std::optional<STerrain> ParseTerrain(std::span<const std::uint8_t> data, std::string& strError)
{
    const CBitReader reader(data);
    if (data.size() % 4 != 0 || reader.GetSize() <= TREE_BIT)
    {
        strError = "the file is too short or its size is not a multiple of 4";
        return std::nullopt;
    }
    if (reader.Read(VERSION_BIT, 16) != VERSION)
    {
        strError = "the file does not start like a terrain file";
        return std::nullopt;
    }

    STerrain terrain;
    terrain.uGridSize = ReadHeaderValue(reader, GRID_VALUE);
    terrain.flMinX = ReadHeaderFloat(reader, MIN_X_VALUE);
    terrain.flMinY = ReadHeaderFloat(reader, MIN_Y_VALUE);
    terrain.flWidth = ReadHeaderFloat(reader, WIDTH_VALUE);
    terrain.flHeightStep = ReadHeaderFloat(reader, HEIGHT_STEP_VALUE);
    terrain.uCornerCount = reader.Read(CORNER_COUNT_BIT, 32);
    terrain.uThirdNumber = reader.Read(THIRD_NUMBER_BIT, 32);
    if (!std::has_single_bit(terrain.uGridSize) || terrain.uGridSize > MAX_GRID_SIZE)
    {
        strError = std::format("impossible grid size {}", terrain.uGridSize);
        return std::nullopt;
    }
    if (!std::isfinite(terrain.flMinX) || !std::isfinite(terrain.flMinY) || !std::isfinite(terrain.flWidth) ||
        terrain.flWidth <= 0.0F)
    {
        strError = "impossible area";
        return std::nullopt;
    }

    if (!CTreeReader(reader, terrain, strError).Read())
    {
        return std::nullopt;
    }
    const std::size_t uNodes = terrain.vecNodes.size() + terrain.vecLeaves.size();
    if (uNodes != reader.Read(NODE_COUNT_BIT, 32))
    {
        strError = std::format("the tree has {} nodes, not as many as the header states", uNodes);
        return std::nullopt;
    }
    return terrain;
}

} // namespace amber::formats
