/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_surface.cpp
 * Purpose: Refining the quadtree into heights, fitting the coarse levels and
 *          turning the result into triangles and lines.
 * Source:  Our own analysis, see docs/formats/terrain.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/terrain_surface.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <format>
#include <unordered_map>
#include <unordered_set>

namespace amber
{

namespace
{

// Depth from which on the values of the file shape the surface. The corners of
// the squares of this depth are fitted to the marks.
constexpr std::uint32_t FITTED_DEPTH = 3;
// With fewer marks inside the area the fit means nothing.
constexpr std::size_t MIN_MARKS = 30;
// Cells larger than this part of the side are split, so that they can bend.
constexpr std::uint32_t MAX_CELL_PARTS = 64;

// How a value turns into height. Both numbers fit the plants best and are not
// explained yet: how much of its highest possible bit, bit width - 1, counts,
// and a common factor.
constexpr double HIGHEST_BIT_SHARE = 0.5;
constexpr double VALUE_FACTOR = 0.75;

constexpr double MARK_RADIUS = 4.0;    // world units
constexpr double MARK_TOLERANCE = 2.0; // world units of height
constexpr int FIT_ROUNDS = 12;
// Smallest distance that the weights of the fit distinguish.
constexpr double FIT_MIN_RESIDUAL = 0.2;
// Pulls neighbouring fitted points towards each other, which decides the points
// without marks.
constexpr double FIT_SMOOTHING = 0.02;

constexpr float GRID_LIFT = 0.05F; // world units above the surface

// The height correction: marks within this distance count, less the further
// they are. The base weight lets it fade out where few marks are near.
constexpr double CORRECTION_RADIUS = 8.0;
constexpr double CORRECTION_BASE_WEIGHT = 0.05;
// A mark further off than this counts as this far off.
constexpr double CORRECTION_LIMIT = 8.0;

// Side of the squares which sort the triangles of CMeshHeights.
constexpr float HEIGHT_CELL = 8.0F;
// Longest edge of a draped triangle, and the most parts an edge is cut into.
constexpr float DRAPE_EDGE = 3.0F;
constexpr int DRAPE_MAX_PARTS = 48;

std::uint64_t Key(std::uint32_t uX, std::uint32_t uY)
{
    return static_cast<std::uint64_t>(uX) << 32U | uY;
}

// Heights of the points of the grid. A point which no value was added to is
// predicted from the points of the next coarser step.
class CHeights
{
public:
    explicit CHeights(std::uint32_t uGridSize) : m_uGridSize(uGridSize)
    {
    }

    void Set(std::uint32_t uX, std::uint32_t uY, double dHeight)
    {
        m_heights[Key(uX, uY)] = dHeight;
    }

    double Get(std::uint32_t uX, std::uint32_t uY)
    {
        const auto it = m_heights.find(Key(uX, uY));
        if (it != m_heights.end())
        {
            return it->second;
        }
        // The largest step both coordinates lie on tells where the point belongs.
        const std::uint32_t uBoth = uX | uY;
        const std::uint32_t uHalf = uBoth != 0 ? uBoth & (0U - uBoth) : m_uGridSize;
        const std::uint32_t uSize = uHalf * 2;
        double dHeight = 0.0;
        if (uX % uSize != 0 && uY % uSize != 0)
        {
            dHeight = Centre(uX - uHalf, uY - uHalf, uSize);
        }
        else if (uX % uSize != 0)
        {
            dHeight = Between(uX - uHalf, uY, static_cast<std::int64_t>(uSize), 0);
        }
        else
        {
            dHeight = Between(uX, uY - uHalf, 0, static_cast<std::int64_t>(uSize));
        }
        Set(uX, uY, dHeight);
        return dHeight;
    }

    // Predicted height half way from (uX, uY) to (uX + iStepX, uY + iStepY):
    // from the two ends and the points one step beyond them.
    double Between(std::uint32_t uX, std::uint32_t uY, std::int64_t iStepX, std::int64_t iStepY)
    {
        const auto At = [&](std::int64_t iSteps)
        {
            return Get(static_cast<std::uint32_t>(std::int64_t{uX} + iSteps * iStepX),
                       static_cast<std::uint32_t>(std::int64_t{uY} + iSteps * iStepY));
        };
        const auto Inside = [&](std::int64_t iSteps)
        {
            const std::int64_t iX = std::int64_t{uX} + iSteps * iStepX;
            const std::int64_t iY = std::int64_t{uY} + iSteps * iStepY;
            return iX >= 0 && iY >= 0 && iX <= m_uGridSize && iY <= m_uGridSize;
        };
        const double dStart = At(0);
        const double dEnd = At(1);
        const bool bBefore = Inside(-1);
        const bool bAfter = Inside(2);
        if (bBefore && bAfter)
        {
            return (9.0 * (dStart + dEnd) - At(-1) - At(2)) / 16.0;
        }
        // At the border of the area three points have to do.
        if (bBefore)
        {
            return (-At(-1) + 6.0 * dStart + 3.0 * dEnd) / 8.0;
        }
        if (bAfter)
        {
            return (-At(2) + 6.0 * dEnd + 3.0 * dStart) / 8.0;
        }
        return (dStart + dEnd) / 2.0;
    }

    // The mean of the predictions along both diagonals of a square.
    double Centre(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize)
    {
        const auto iSize = static_cast<std::int64_t>(uSize);
        return (Between(uX, uY, iSize, iSize) + Between(uX + uSize, uY, -iSize, iSize)) / 2.0;
    }

private:
    std::uint32_t m_uGridSize;
    std::unordered_map<std::uint64_t, double> m_heights;
};

double DecodeValue(const formats::STerrainValue& value, std::uint32_t uWidth)
{
    double dMagnitude = value.uMagnitude;
    const std::uint32_t uHighest = 1U << (uWidth - 1);
    if (value.uMagnitude >= uHighest)
    {
        dMagnitude -= (1.0 - HIGHEST_BIT_SHARE) * uHighest;
    }
    return VALUE_FACTOR * (value.bNegative ? -dMagnitude : dMagnitude);
}

class CTerrainShape
{
public:
    explicit CTerrainShape(const formats::STerrain& terrain) : m_terrain(terrain)
    {
        const std::uint32_t uDepths = static_cast<std::uint32_t>(std::bit_width(terrain.uGridSize)) - 1;
        m_uDepth = std::min(FITTED_DEPTH, uDepths);
        m_vecLevels.resize(uDepths);
        for (const formats::STerrainNode& node : terrain.vecNodes)
        {
            m_divided[node.square.uSize].insert(Key(node.square.uX, node.square.uY));
            const auto uDepth =
                static_cast<std::uint32_t>(std::countr_zero(terrain.uGridSize) - std::countr_zero(node.square.uSize));
            m_vecLevels[uDepth].push_back(&node);
        }
    }

    // Fitted points along each side.
    std::uint32_t GetFittedPerSide() const
    {
        return (1U << m_uDepth) + 1;
    }

    // Heights with the fitted points set to vecFitted. flScale multiplies the
    // values of the file.
    CHeights Refine(const std::vector<double>& vecFitted, double dScale) const
    {
        CHeights heights(m_terrain.uGridSize);
        const std::uint32_t uSide = GetFittedPerSide();
        const std::uint32_t uStep = m_terrain.uGridSize >> m_uDepth;
        for (std::uint32_t j = 0; j < uSide; ++j)
        {
            for (std::uint32_t i = 0; i < uSide; ++i)
            {
                heights.Set(i * uStep, j * uStep, vecFitted[j * uSide + i]);
            }
        }
        std::vector<double> vecCentres;
        for (std::size_t uDepth = m_uDepth; uDepth < m_vecLevels.size(); ++uDepth)
        {
            // The middles of all edges of one depth come before its centres.
            for (const formats::STerrainNode* pNode : m_vecLevels[uDepth])
            {
                const formats::STerrainSquare& square = pNode->square;
                const std::uint32_t uHalf = square.uSize / 2;
                const auto iSize = static_cast<std::int64_t>(square.uSize);
                const double dLower = heights.Between(square.uX, square.uY, iSize, 0) +
                                      dScale * DecodeValue(pNode->values[0], pNode->uWidth);
                heights.Set(square.uX + uHalf, square.uY, dLower);
                const double dLeft = heights.Between(square.uX, square.uY, 0, iSize) +
                                     dScale * DecodeValue(pNode->values[2], pNode->uWidth);
                heights.Set(square.uX, square.uY + uHalf, dLeft);
            }
            vecCentres.clear();
            for (const formats::STerrainNode* pNode : m_vecLevels[uDepth])
            {
                const formats::STerrainSquare& square = pNode->square;
                vecCentres.push_back(heights.Centre(square.uX, square.uY, square.uSize) +
                                     dScale * DecodeValue(pNode->values[1], pNode->uWidth));
            }
            for (std::size_t i = 0; i < vecCentres.size(); ++i)
            {
                const formats::STerrainSquare& square = m_vecLevels[uDepth][i]->square;
                heights.Set(square.uX + square.uSize / 2, square.uY + square.uSize / 2, vecCentres[i]);
            }
        }
        return heights;
    }

    // The height at a point between the points of the grid, from the corners of
    // the cell around it. flX and flY are in steps of the grid, inside the area.
    double Sample(CHeights& heights, double dX, double dY) const
    {
        std::uint32_t uX = 0;
        std::uint32_t uY = 0;
        std::uint32_t uSize = m_terrain.uGridSize;
        while (uSize > (m_terrain.uGridSize >> m_uDepth) || IsDivided(uX, uY, uSize))
        {
            uSize /= 2;
            uX += dX - uX >= uSize ? uSize : 0;
            uY += dY - uY >= uSize ? uSize : 0;
        }
        const double dShareX = (dX - uX) / uSize;
        const double dShareY = (dY - uY) / uSize;
        const double dLower = heights.Get(uX, uY) * (1.0 - dShareX) + heights.Get(uX + uSize, uY) * dShareX;
        const double dUpper =
            heights.Get(uX, uY + uSize) * (1.0 - dShareX) + heights.Get(uX + uSize, uY + uSize) * dShareX;
        return dLower * (1.0 - dShareY) + dUpper * dShareY;
    }

private:
    bool IsDivided(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize) const
    {
        const auto it = m_divided.find(uSize);
        return it != m_divided.end() && it->second.contains(Key(uX, uY));
    }

    const formats::STerrain& m_terrain;
    std::uint32_t m_uDepth = 0;
    std::vector<std::vector<const formats::STerrainNode*>> m_vecLevels;
    // The lower left corners of the divided squares by their size.
    std::unordered_map<std::uint32_t, std::unordered_set<std::uint64_t>> m_divided;
};

// Solves matrix * x = vecRight for a symmetric, positive definite matrix.
std::vector<double> Solve(std::vector<double> vecMatrix, std::vector<double> vecRight)
{
    const std::size_t uSize = vecRight.size();
    for (std::size_t i = 0; i < uSize; ++i)
    {
        for (std::size_t uRow = i + 1; uRow < uSize; ++uRow)
        {
            const double dFactor = vecMatrix[uRow * uSize + i] / vecMatrix[i * uSize + i];
            if (dFactor == 0.0)
            {
                continue;
            }
            for (std::size_t uColumn = i; uColumn < uSize; ++uColumn)
            {
                vecMatrix[uRow * uSize + uColumn] -= dFactor * vecMatrix[i * uSize + uColumn];
            }
            vecRight[uRow] -= dFactor * vecRight[i];
        }
    }
    for (std::size_t i = uSize; i-- > 0;)
    {
        for (std::size_t uColumn = i + 1; uColumn < uSize; ++uColumn)
        {
            vecRight[i] -= vecMatrix[i * uSize + uColumn] * vecRight[uColumn];
        }
        vecRight[i] /= vecMatrix[i * uSize + i];
    }
    return vecRight;
}

double Median(std::vector<double> vecValues)
{
    const auto middle = vecValues.begin() + static_cast<std::ptrdiff_t>(vecValues.size() / 2);
    std::nth_element(vecValues.begin(), middle, vecValues.end());
    return *middle;
}

// Finds the fitted points x with basis * x close to vecTarget, one row of the
// basis per mark. Marks far off count less (iteratively reweighted).
std::vector<double> Fit(const std::vector<double>& vecBasis, const std::vector<double>& vecTarget, std::uint32_t uSide,
                        double& dError)
{
    const std::size_t uUnknowns = std::size_t{uSide} * uSide;
    const std::size_t uMarks = vecTarget.size();
    // Pulls points which nothing else decides towards the usual height.
    const double dUsual = Median(vecTarget);
    constexpr double USUAL_WEIGHT = 1e-6;

    std::vector<double> vecWeights(uMarks, 1.0);
    std::vector<double> vecResiduals(uMarks, 0.0);
    std::vector<double> vecFitted;
    for (int iRound = 0; iRound < FIT_ROUNDS; ++iRound)
    {
        std::vector<double> vecMatrix(uUnknowns * uUnknowns, 0.0);
        std::vector<double> vecRight(uUnknowns, USUAL_WEIGHT * dUsual);
        for (std::size_t i = 0; i < uUnknowns; ++i)
        {
            vecMatrix[i * uUnknowns + i] = USUAL_WEIGHT;
        }
        const auto Join = [&](std::size_t uFirst, std::size_t uSecond)
        {
            vecMatrix[uFirst * uUnknowns + uFirst] += FIT_SMOOTHING;
            vecMatrix[uSecond * uUnknowns + uSecond] += FIT_SMOOTHING;
            vecMatrix[uFirst * uUnknowns + uSecond] -= FIT_SMOOTHING;
            vecMatrix[uSecond * uUnknowns + uFirst] -= FIT_SMOOTHING;
        };
        for (std::size_t j = 0; j < uSide; ++j)
        {
            for (std::size_t i = 0; i < uSide; ++i)
            {
                if (i + 1 < uSide)
                {
                    Join(j * uSide + i, j * uSide + i + 1);
                }
                if (j + 1 < uSide)
                {
                    Join(j * uSide + i, (j + 1) * uSide + i);
                }
            }
        }

        std::vector<std::size_t> vecUsed;
        for (std::size_t uMark = 0; uMark < uMarks; ++uMark)
        {
            const double* pRow = vecBasis.data() + uMark * uUnknowns;
            vecUsed.clear();
            for (std::size_t i = 0; i < uUnknowns; ++i)
            {
                if (pRow[i] != 0.0)
                {
                    vecUsed.push_back(i);
                }
            }
            for (const std::size_t i : vecUsed)
            {
                vecRight[i] += vecWeights[uMark] * pRow[i] * vecTarget[uMark];
                for (const std::size_t j : vecUsed)
                {
                    vecMatrix[i * uUnknowns + j] += vecWeights[uMark] * pRow[i] * pRow[j];
                }
            }
        }
        vecFitted = Solve(std::move(vecMatrix), std::move(vecRight));

        for (std::size_t uMark = 0; uMark < uMarks; ++uMark)
        {
            double dSurface = 0.0;
            for (std::size_t i = 0; i < uUnknowns; ++i)
            {
                dSurface += vecBasis[uMark * uUnknowns + i] * vecFitted[i];
            }
            vecResiduals[uMark] = std::abs(vecTarget[uMark] - dSurface);
            vecWeights[uMark] = 1.0 / std::max(vecResiduals[uMark], FIT_MIN_RESIDUAL);
        }
    }
    dError = Median(vecResiduals);
    return vecFitted;
}

// Appends the points of the edge from a to b which are corners of cells, with b
// but without a. Without them neighbouring cells of different size leave cracks.
void AppendEdge(const std::unordered_set<std::uint64_t>& corners, std::array<std::uint32_t, 2> a,
                std::array<std::uint32_t, 2> b, std::vector<std::array<std::uint32_t, 2>>& vecOutline)
{
    const std::array<std::uint32_t, 2> middle = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2};
    if (middle != a && middle != b && corners.contains(Key(middle[0], middle[1])))
    {
        AppendEdge(corners, a, middle, vecOutline);
        AppendEdge(corners, middle, b, vecOutline);
        return;
    }
    vecOutline.push_back(b);
}

void BuildTriangles(const formats::STerrain& terrain, CHeights& heights, STerrainSurface& surface)
{
    std::vector<formats::STerrainSquare> vecCells;
    const std::uint32_t uLargest = std::max(terrain.uGridSize / MAX_CELL_PARTS, 1U);
    for (const formats::STerrainSquare& leaf : terrain.vecLeaves)
    {
        const std::uint32_t uSize = std::min(leaf.uSize, uLargest);
        for (std::uint32_t uY = 0; uY < leaf.uSize; uY += uSize)
        {
            for (std::uint32_t uX = 0; uX < leaf.uSize; uX += uSize)
            {
                vecCells.push_back({leaf.uX + uX, leaf.uY + uY, uSize});
            }
        }
    }
    std::unordered_set<std::uint64_t> corners;
    for (const formats::STerrainSquare& cell : vecCells)
    {
        for (std::uint32_t uCorner = 0; uCorner < 4; ++uCorner)
        {
            corners.insert(Key(cell.uX + (uCorner & 1U) * cell.uSize, cell.uY + (uCorner >> 1U) * cell.uSize));
        }
    }

    const float flStep = terrain.flWidth / static_cast<float>(terrain.uGridSize);
    const auto Point = [&](std::array<std::uint32_t, 2> point)
    {
        return SVector3{terrain.flMinX + static_cast<float>(point[0]) * flStep,
                        terrain.flMinY + static_cast<float>(point[1]) * flStep,
                        static_cast<float>(heights.Get(point[0], point[1]))};
    };
    const auto AddTriangle = [&](const SVector3& a, const SVector3& b, const SVector3& c)
    {
        const SVector3 normal = Normalize(Cross(b - a, c - a));
        for (const SVector3& position : {a, b, c})
        {
            surface.mesh.vecVertices.push_back({position, normal, {0.0F, 0.0F}});
        }
    };

    std::vector<std::array<std::uint32_t, 2>> vecOutline;
    for (const formats::STerrainSquare& cell : vecCells)
    {
        const std::uint32_t uRight = cell.uX + cell.uSize;
        const std::uint32_t uTop = cell.uY + cell.uSize;
        const std::array<std::array<std::uint32_t, 2>, 4> around = {
            {{cell.uX, cell.uY}, {uRight, cell.uY}, {uRight, uTop}, {cell.uX, uTop}}};
        vecOutline.clear();
        for (std::size_t i = 0; i < around.size(); ++i)
        {
            AppendEdge(corners, around[i], around[(i + 1) % around.size()], vecOutline);
        }
        if (vecOutline.size() == around.size())
        {
            AddTriangle(Point(around[0]), Point(around[1]), Point(around[2]));
            AddTriangle(Point(around[0]), Point(around[2]), Point(around[3]));
        }
        else
        {
            const SVector3 centre = Point({cell.uX + cell.uSize / 2, cell.uY + cell.uSize / 2});
            for (std::size_t i = 0; i < vecOutline.size(); ++i)
            {
                AddTriangle(centre, Point(vecOutline[i]), Point(vecOutline[(i + 1) % vecOutline.size()]));
            }
        }
        const SVector3 lift = {0.0F, 0.0F, GRID_LIFT};
        for (std::size_t i = 0; i < vecOutline.size(); ++i)
        {
            surface.vecLines.push_back(Point(vecOutline[i]) + lift);
            surface.vecLines.push_back(Point(vecOutline[(i + 1) % vecOutline.size()]) + lift);
        }
    }
    surface.mesh.vecParts = {{0, 0, surface.mesh.vecVertices.size()}};
}

std::int32_t CellOf(float flValue, float flSide)
{
    return static_cast<std::int32_t>(std::floor(flValue / flSide));
}

std::uint64_t CellKey(std::int32_t iX, std::int32_t iY)
{
    return Key(static_cast<std::uint32_t>(iX), static_cast<std::uint32_t>(iY));
}

// What has to be added to a surface so that it comes close to the marks.
class CCorrection
{
public:
    CCorrection(std::span<const SVector3> marks, const CMeshHeights& surface)
    {
        const auto flSide = static_cast<float>(CORRECTION_RADIUS);
        for (const SVector3& mark : marks)
        {
            if (const auto height = surface.Find(mark.flX, mark.flY))
            {
                const double dOff =
                    std::clamp(static_cast<double>(mark.flZ) - *height, -CORRECTION_LIMIT, CORRECTION_LIMIT);
                m_cells[CellKey(CellOf(mark.flX, flSide), CellOf(mark.flY, flSide))].push_back(
                    {mark.flX, mark.flY, static_cast<float>(dOff)});
            }
        }
    }

    float At(float flX, float flY) const
    {
        const auto flSide = static_cast<float>(CORRECTION_RADIUS);
        double dSum = 0.0;
        double dWeights = CORRECTION_BASE_WEIGHT;
        for (std::int32_t iY = CellOf(flY, flSide) - 1; iY <= CellOf(flY, flSide) + 1; ++iY)
        {
            for (std::int32_t iX = CellOf(flX, flSide) - 1; iX <= CellOf(flX, flSide) + 1; ++iX)
            {
                const auto it = m_cells.find(CellKey(iX, iY));
                if (it == m_cells.end())
                {
                    continue;
                }
                for (const SVector3& off : it->second)
                {
                    const double dX = off.flX - flX;
                    const double dY = off.flY - flY;
                    const double dNear = 1.0 - (dX * dX + dY * dY) / (CORRECTION_RADIUS * CORRECTION_RADIUS);
                    if (dNear > 0.0)
                    {
                        // Marks at the point itself dominate.
                        const double dWeight = dNear * dNear / (dX * dX + dY * dY + 0.25);
                        dSum += dWeight * off.flZ;
                        dWeights += dWeight;
                    }
                }
            }
        }
        return static_cast<float>(dSum / dWeights);
    }

private:
    // Position and difference in height of the marks.
    std::unordered_map<std::uint64_t, std::vector<SVector3>> m_cells;
};

void SetFaceNormals(SMesh& mesh)
{
    for (std::size_t i = 0; i + 2 < mesh.vecVertices.size(); i += 3)
    {
        const SVector3 a = mesh.vecVertices[i].position;
        const SVector3 normal =
            Normalize(Cross(mesh.vecVertices[i + 1].position - a, mesh.vecVertices[i + 2].position - a));
        for (std::size_t j = i; j < i + 3; ++j)
        {
            mesh.vecVertices[j].normal = normal;
        }
    }
}

float MedianDistance(std::span<const SVector3> marks, const CMeshHeights& surface)
{
    std::vector<double> vecDistances;
    for (const SVector3& mark : marks)
    {
        if (const auto height = surface.Find(mark.flX, mark.flY))
        {
            vecDistances.push_back(std::abs(static_cast<double>(mark.flZ) - *height));
        }
    }
    return vecDistances.empty() ? 0.0F : static_cast<float>(Median(vecDistances));
}

} // namespace

CMeshHeights::CMeshHeights(const SMesh& mesh) : m_mesh(mesh)
{
    for (std::size_t i = 0; i + 2 < mesh.vecVertices.size(); i += 3)
    {
        const SVector3& a = mesh.vecVertices[i].position;
        const SVector3& b = mesh.vecVertices[i + 1].position;
        const SVector3& c = mesh.vecVertices[i + 2].position;
        const std::int32_t iLastX = CellOf(std::max({a.flX, b.flX, c.flX}), HEIGHT_CELL);
        const std::int32_t iLastY = CellOf(std::max({a.flY, b.flY, c.flY}), HEIGHT_CELL);
        for (std::int32_t iY = CellOf(std::min({a.flY, b.flY, c.flY}), HEIGHT_CELL); iY <= iLastY; ++iY)
        {
            for (std::int32_t iX = CellOf(std::min({a.flX, b.flX, c.flX}), HEIGHT_CELL); iX <= iLastX; ++iX)
            {
                m_cells[CellKey(iX, iY)].push_back(i);
            }
        }
    }
}

std::optional<float> CMeshHeights::Find(float flX, float flY) const
{
    const auto it = m_cells.find(CellKey(CellOf(flX, HEIGHT_CELL), CellOf(flY, HEIGHT_CELL)));
    if (it == m_cells.end())
    {
        return std::nullopt;
    }
    for (const std::size_t i : it->second)
    {
        const SVector3& a = m_mesh.vecVertices[i].position;
        const SVector3& b = m_mesh.vecVertices[i + 1].position;
        const SVector3& c = m_mesh.vecVertices[i + 2].position;
        // Shares of the corners a and b at the point.
        const float flArea = (b.flY - c.flY) * (a.flX - c.flX) + (c.flX - b.flX) * (a.flY - c.flY);
        if (flArea == 0.0F)
        {
            continue;
        }
        const float flA = ((b.flY - c.flY) * (flX - c.flX) + (c.flX - b.flX) * (flY - c.flY)) / flArea;
        const float flB = ((c.flY - a.flY) * (flX - c.flX) + (a.flX - c.flX) * (flY - c.flY)) / flArea;
        constexpr float EDGE = 1e-4F;
        if (flA >= -EDGE && flB >= -EDGE && flA + flB <= 1.0F + EDGE)
        {
            return flA * a.flZ + flB * b.flZ + (1.0F - flA - flB) * c.flZ;
        }
    }
    return std::nullopt;
}

SMesh DrapeMesh(const SMesh& mesh, std::span<const SDrapedInstance> instances, const CMeshHeights& ground)
{
    SMesh result;
    for (const SMeshPart& part : mesh.vecParts)
    {
        const std::size_t uFirst = result.vecVertices.size();
        for (const SDrapedInstance& instance : instances)
        {
            for (std::size_t i = part.uFirstVertex; i + 2 < part.uFirstVertex + part.uVertexCount; i += 3)
            {
                std::array<SMeshVertex, 3> corners = {mesh.vecVertices[i], mesh.vecVertices[i + 1],
                                                      mesh.vecVertices[i + 2]};
                for (SMeshVertex& corner : corners)
                {
                    corner.position = TransformPoint(instance.transform, corner.position);
                }
                const float flLongest = std::max({Length(corners[1].position - corners[0].position),
                                                  Length(corners[2].position - corners[1].position),
                                                  Length(corners[0].position - corners[2].position)});
                const int iParts = std::clamp(static_cast<int>(std::ceil(flLongest / DRAPE_EDGE)), 1, DRAPE_MAX_PARTS);

                // The point iAlong parts towards the second and iAcross parts
                // towards the third corner, on the ground.
                const auto At = [&](int iAlong, int iAcross)
                {
                    const float flB = static_cast<float>(iAlong) / static_cast<float>(iParts);
                    const float flC = static_cast<float>(iAcross) / static_cast<float>(iParts);
                    const float flA = 1.0F - flB - flC;
                    SMeshVertex vertex = corners[0];
                    vertex.position = corners[0].position * flA + corners[1].position * flB + corners[2].position * flC;
                    vertex.textureCoordinate = {
                        corners[0].textureCoordinate.flX * flA + corners[1].textureCoordinate.flX * flB +
                            corners[2].textureCoordinate.flX * flC,
                        corners[0].textureCoordinate.flY * flA + corners[1].textureCoordinate.flY * flB +
                            corners[2].textureCoordinate.flY * flC};
                    if (const auto height = ground.Find(vertex.position.flX, vertex.position.flY))
                    {
                        vertex.position.flZ = *height + instance.flLift;
                    }
                    return vertex;
                };
                for (int iAcross = 0; iAcross < iParts; ++iAcross)
                {
                    for (int iAlong = 0; iAlong + iAcross < iParts; ++iAlong)
                    {
                        result.vecVertices.insert(
                            result.vecVertices.end(),
                            {At(iAlong, iAcross), At(iAlong + 1, iAcross), At(iAlong, iAcross + 1)});
                        if (iAlong + iAcross + 1 < iParts)
                        {
                            result.vecVertices.insert(
                                result.vecVertices.end(),
                                {At(iAlong + 1, iAcross), At(iAlong + 1, iAcross + 1), At(iAlong, iAcross + 1)});
                        }
                    }
                }
            }
        }
        result.vecParts.push_back({part.uMaterialSlot, uFirst, result.vecVertices.size() - uFirst});
    }
    SetFaceNormals(result);
    return result;
}

bool IsGroundPlant(std::string_view strModelName)
{
    return strModelName.starts_with('V');
}

SVector3 FindFootPoint(const SMesh& mesh, const SVector3& position, const SMatrix4& transform)
{
    if (mesh.vecVertices.empty())
    {
        return position;
    }
    float flLowest = TransformPoint(transform, mesh.vecVertices.front().position).flZ;
    for (const SMeshVertex& vertex : mesh.vecVertices)
    {
        flLowest = std::min(flLowest, TransformPoint(transform, vertex.position).flZ);
    }
    return {position.flX, position.flY, flLowest};
}

std::vector<SVector3> SelectGroundMarks(const std::vector<SVector3>& vecPositions)
{
    const auto Cell = [](float flValue)
    { return static_cast<std::int32_t>(std::floor(static_cast<double>(flValue) / MARK_RADIUS)); };
    const auto CellKey = [](std::int32_t iX, std::int32_t iY)
    { return Key(static_cast<std::uint32_t>(iX), static_cast<std::uint32_t>(iY)); };

    std::unordered_map<std::uint64_t, std::vector<std::size_t>> cells;
    for (std::size_t i = 0; i < vecPositions.size(); ++i)
    {
        cells[CellKey(Cell(vecPositions[i].flX), Cell(vecPositions[i].flY))].push_back(i);
    }

    std::vector<SVector3> vecMarks;
    std::vector<double> vecNear;
    for (std::size_t i = 0; i < vecPositions.size(); ++i)
    {
        const SVector3& position = vecPositions[i];
        vecNear.clear();
        for (std::int32_t iY = Cell(position.flY) - 1; iY <= Cell(position.flY) + 1; ++iY)
        {
            for (std::int32_t iX = Cell(position.flX) - 1; iX <= Cell(position.flX) + 1; ++iX)
            {
                const auto it = cells.find(CellKey(iX, iY));
                if (it == cells.end())
                {
                    continue;
                }
                for (const std::size_t j : it->second)
                {
                    const double dX = vecPositions[j].flX - position.flX;
                    const double dY = vecPositions[j].flY - position.flY;
                    if (j != i && dX * dX + dY * dY <= MARK_RADIUS * MARK_RADIUS)
                    {
                        vecNear.push_back(vecPositions[j].flZ);
                    }
                }
            }
        }
        if (!vecNear.empty() && std::abs(position.flZ - Median(vecNear)) <= MARK_TOLERANCE)
        {
            vecMarks.push_back(position);
        }
    }
    return vecMarks;
}

std::optional<STerrainSurface> BuildTerrainSurface(const formats::STerrain& terrain, std::span<const SVector3> marks,
                                                   std::string& strError)
{
    if (!std::has_single_bit(terrain.uGridSize) || terrain.uGridSize < 2 || !(terrain.flWidth > 0.0F))
    {
        strError = "the terrain has no usable grid";
        return std::nullopt;
    }
    // Position in steps of the grid and height of the marks inside the area.
    std::vector<std::array<double, 3>> vecInside;
    for (const SVector3& mark : marks)
    {
        const double dScale = static_cast<double>(terrain.uGridSize) / terrain.flWidth;
        const double dX = (mark.flX - terrain.flMinX) * dScale;
        const double dY = (mark.flY - terrain.flMinY) * dScale;
        if (dX >= 0.0 && dY >= 0.0 && dX < terrain.uGridSize && dY < terrain.uGridSize)
        {
            vecInside.push_back({dX, dY, mark.flZ});
        }
    }
    if (vecInside.size() < MIN_MARKS)
    {
        strError =
            std::format("{} height marks lie inside the area, at least {} are needed", vecInside.size(), MIN_MARKS);
        return std::nullopt;
    }

    const CTerrainShape shape(terrain);
    const std::uint32_t uSide = shape.GetFittedPerSide();
    const std::size_t uUnknowns = std::size_t{uSide} * uSide;
    const double dHeightStep = terrain.flHeightStep;

    // The surface depends linearly on the fitted points: one pass with the
    // values of the file alone, and one per point alone.
    std::vector<double> vecTarget;
    {
        CHeights heights = shape.Refine(std::vector<double>(uUnknowns, 0.0), dHeightStep);
        for (const auto& mark : vecInside)
        {
            vecTarget.push_back(mark[2] - shape.Sample(heights, mark[0], mark[1]));
        }
    }
    std::vector<double> vecBasis(vecInside.size() * uUnknowns, 0.0);
    std::vector<double> vecUnit(uUnknowns, 0.0);
    for (std::size_t i = 0; i < uUnknowns; ++i)
    {
        vecUnit[i] = 1.0;
        CHeights heights = shape.Refine(vecUnit, 0.0);
        for (std::size_t uMark = 0; uMark < vecInside.size(); ++uMark)
        {
            vecBasis[uMark * uUnknowns + i] = shape.Sample(heights, vecInside[uMark][0], vecInside[uMark][1]);
        }
        vecUnit[i] = 0.0;
    }

    double dError = 0.0;
    const std::vector<double> vecFitted = Fit(vecBasis, vecTarget, uSide, dError);

    STerrainSurface surface;
    surface.uMarks = vecInside.size();
    surface.flError = static_cast<float>(dError);
    CHeights heights = shape.Refine(vecFitted, dHeightStep);
    BuildTriangles(terrain, heights, surface);

    const CMeshHeights plain(surface.mesh);
    const CCorrection correction(marks, plain);
    surface.correctedMesh = surface.mesh;
    for (SMeshVertex& vertex : surface.correctedMesh.vecVertices)
    {
        vertex.position.flZ += correction.At(vertex.position.flX, vertex.position.flY);
    }
    SetFaceNormals(surface.correctedMesh);
    surface.vecCorrectedLines = surface.vecLines;
    for (SVector3& point : surface.vecCorrectedLines)
    {
        point.flZ += correction.At(point.flX, point.flY);
    }
    surface.flCorrectedError = MedianDistance(marks, CMeshHeights(surface.correctedMesh));
    return surface;
}

} // namespace amber
