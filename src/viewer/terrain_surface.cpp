/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_surface.cpp
 * Purpose: Computing the heights of a terrain and turning them into triangles
 *          and lines.
 * Source:  Our own analysis, see docs/formats/terrain.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/terrain_surface.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace amber
{

namespace
{

// Leaves from this size on are cut into their quarters if a neighbor is divided.
constexpr std::uint32_t QUARTERED_SIZE = 8;

constexpr float GRID_LIFT = 0.05F; // world units above the surface

// Side of the squares which sort the triangles of CMeshHeights.
constexpr float HEIGHT_CELL = 8.0F;
// Pieces of draped triangles smaller than this are left out.
constexpr double SMALLEST_PIECE = 1e-6; // square world units

using GridPoint = std::array<std::uint32_t, 2>;

std::uint64_t Key(std::uint32_t uX, std::uint32_t uY)
{
    return static_cast<std::uint64_t>(uX) << 32U | uY;
}

// A square or a point together with a power of two. Coordinates have at most 24
// bits.
std::uint64_t SizedKey(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize)
{
    return static_cast<std::uint64_t>(std::countr_zero(uSize)) << 48U | static_cast<std::uint64_t>(uX) << 24U | uY;
}

// Of the two diagonals of a square, the one from the lower left to the upper right
// corner is used if this is true, else the other one. The diagonal used runs
// through the center of the parent.
bool IsRising(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize)
{
    return (uX / uSize + uY / uSize) % 2 == 0;
}

// A square which is drawn as two triangles, and the size of the leaf it belongs
// to.
struct SCell
{
    formats::STerrainSquare square;
    std::uint32_t uLeafSize;
};

std::vector<SCell> FindCells(const formats::STerrain& terrain)
{
    std::unordered_set<std::uint64_t> divided;
    for (const formats::STerrainNode& node : terrain.vecNodes)
    {
        divided.insert(SizedKey(node.square.uX, node.square.uY, node.square.uSize));
    }
    std::vector<SCell> vecCells;
    vecCells.reserve(terrain.vecLeaves.size());
    for (const formats::STerrainSquare& leaf : terrain.vecLeaves)
    {
        // A neighbor of the same size which is divided has smaller leaves along
        // the common side.
        const auto IsDivided = [&](std::int64_t iStepX, std::int64_t iStepY)
        {
            const std::int64_t iX = std::int64_t{leaf.uX} + iStepX * leaf.uSize;
            const std::int64_t iY = std::int64_t{leaf.uY} + iStepY * leaf.uSize;
            return iX >= 0 && iY >= 0 && iX < terrain.uGridSize && iY < terrain.uGridSize &&
                   divided.contains(
                       SizedKey(static_cast<std::uint32_t>(iX), static_cast<std::uint32_t>(iY), leaf.uSize));
        };
        if (leaf.uSize >= QUARTERED_SIZE &&
            (IsDivided(-1, 0) || IsDivided(1, 0) || IsDivided(0, -1) || IsDivided(0, 1)))
        {
            const std::uint32_t uHalf = leaf.uSize / 2;
            for (std::uint32_t uQuarter = 0; uQuarter < 4; ++uQuarter)
            {
                vecCells.push_back(
                    {{leaf.uX + (uQuarter & 1U) * uHalf, leaf.uY + (uQuarter >> 1U) * uHalf, uHalf}, leaf.uSize});
            }
        }
        else
        {
            vecCells.push_back({leaf, leaf.uSize});
        }
    }
    return vecCells;
}

// The corners of all cells, each with the size of the smallest leaf it belongs to.
using Corners = std::unordered_map<std::uint64_t, std::uint32_t>;

// Appends the corners of other cells which lie between a and b, both given along
// one side of a cell, in the order from a to b.
void AppendBetween(const Corners& corners, const GridPoint& a, const GridPoint& b, std::vector<GridPoint>& vecPoints)
{
    const GridPoint middle = {(a[0] + b[0]) / 2, (a[1] + b[1]) / 2};
    if (middle != a && middle != b && corners.contains(Key(middle[0], middle[1])))
    {
        AppendBetween(corners, a, middle, vecPoints);
        vecPoints.push_back(middle);
        AppendBetween(corners, middle, b, vecPoints);
    }
}

void BuildTriangles(const formats::STerrain& terrain, STerrainSurface& surface)
{
    const std::vector<SCell> vecCells = FindCells(terrain);
    const auto AroundOf = [](const formats::STerrainSquare& square)
    {
        const std::uint32_t uRight = square.uX + square.uSize;
        const std::uint32_t uTop = square.uY + square.uSize;
        return std::array<GridPoint, 4>{
            {{square.uX, square.uY}, {uRight, square.uY}, {uRight, uTop}, {square.uX, uTop}}};
    };
    Corners corners;
    for (const SCell& cell : vecCells)
    {
        for (const GridPoint& corner : AroundOf(cell.square))
        {
            const auto it = corners.try_emplace(Key(corner[0], corner[1]), cell.uLeafSize).first;
            it->second = std::min(it->second, cell.uLeafSize);
        }
    }

    CTerrainHeights heights(terrain);
    const float flStep = terrain.flWidth / static_cast<float>(terrain.uGridSize);
    // A corner on the upper or right border of the area lies behind the last point
    // of the grid and takes the height of a point two leaf sizes further inwards.
    const auto Point = [&](const GridPoint& point)
    {
        GridPoint source = point;
        if (point[0] >= terrain.uGridSize || point[1] >= terrain.uGridSize)
        {
            const std::uint32_t uBack = 2 * corners.at(Key(point[0], point[1]));
            for (std::uint32_t& uCoordinate : source)
            {
                if (uCoordinate >= terrain.uGridSize)
                {
                    uCoordinate = terrain.uGridSize > uBack ? terrain.uGridSize - uBack : 0;
                }
            }
        }
        return SVector3{terrain.flMinX + static_cast<float>(point[0]) * flStep,
                        terrain.flMinY + static_cast<float>(point[1]) * flStep,
                        static_cast<float>(heights.Get(source[0], source[1]))};
    };
    const auto AddTriangle = [&](const SVector3& a, const SVector3& b, const SVector3& c)
    {
        for (const SVector3& position : {a, b, c})
        {
            surface.mesh.vecVertices.push_back({position, {}, {0.0F, 0.0F}});
        }
    };

    std::vector<GridPoint> vecLegs;
    std::array<std::vector<SVector3>, 2> halves;
    for (const SCell& cell : vecCells)
    {
        const std::array<GridPoint, 4> around = AroundOf(cell.square);
        const std::size_t uFirst = IsRising(cell.square.uX, cell.square.uY, cell.square.uSize) ? 0 : 1;
        // The two halves on both sides of the diagonal.
        for (std::size_t uHalf = 0; uHalf < halves.size(); ++uHalf)
        {
            const std::size_t uStart = uFirst + 2 * uHalf;
            const GridPoint& a = around[uStart % 4];
            const GridPoint& b = around[(uStart + 1) % 4];
            const GridPoint& c = around[(uStart + 2) % 4];
            // The two sides of this half, with the corners of smaller neighbors.
            vecLegs.assign(1, a);
            AppendBetween(corners, a, b, vecLegs);
            vecLegs.push_back(b);
            AppendBetween(corners, b, c, vecLegs);
            vecLegs.push_back(c);
            std::vector<SVector3>& vecPositions = halves[uHalf];
            vecPositions.clear();
            for (const GridPoint& point : vecLegs)
            {
                vecPositions.push_back(Point(point));
            }
        }
        // With corners of smaller neighbors both halves become fans around the
        // middle of the diagonal, which keeps its shape away from those corners
        // and leaves no cracks. If only one half were a fan, the other one would
        // not share the vertex in the middle, and the light would jump there.
        const bool bFans = halves[0].size() > 3 || halves[1].size() > 3;
        for (const std::vector<SVector3>& vecPositions : halves)
        {
            if (!bFans)
            {
                AddTriangle(vecPositions[0], vecPositions[1], vecPositions[2]);
            }
            else
            {
                const SVector3 middle = (vecPositions.front() + vecPositions.back()) * 0.5F;
                for (std::size_t i = 0; i + 1 < vecPositions.size(); ++i)
                {
                    AddTriangle(middle, vecPositions[i], vecPositions[i + 1]);
                }
            }
            const SVector3 lift = {0.0F, 0.0F, GRID_LIFT};
            for (std::size_t i = 0; i + 1 < vecPositions.size(); ++i)
            {
                surface.vecLines.push_back(vecPositions[i] + lift);
                surface.vecLines.push_back(vecPositions[i + 1] + lift);
            }
        }
    }
    surface.mesh.vecParts = {{0, 0, surface.mesh.vecVertices.size()}};
}

// Gives all vertices at the same place one normal, the mean of the triangles
// around it weighted by their area, so that the light changes smoothly across the
// surface. The mesh must not have two heights at one place seen from above.
void SetSmoothNormals(SMesh& mesh)
{
    const auto PlaceOf = [](const SVector3& position)
    { return Key(std::bit_cast<std::uint32_t>(position.flX), std::bit_cast<std::uint32_t>(position.flY)); };
    std::unordered_map<std::uint64_t, SVector3> sums;
    for (std::size_t i = 0; i + 2 < mesh.vecVertices.size(); i += 3)
    {
        const SVector3 a = mesh.vecVertices[i].position;
        // Its length is twice the area of the triangle.
        const SVector3 normal = Cross(mesh.vecVertices[i + 1].position - a, mesh.vecVertices[i + 2].position - a);
        for (std::size_t j = i; j < i + 3; ++j)
        {
            SVector3& sum = sums.try_emplace(PlaceOf(mesh.vecVertices[j].position), SVector3{}).first->second;
            sum = sum + normal;
        }
    }
    for (SMeshVertex& vertex : mesh.vecVertices)
    {
        vertex.normal = Normalize(sums.at(PlaceOf(vertex.position)));
    }
}

std::int32_t CellOf(float flValue, float flSide)
{
    return static_cast<std::int32_t>(std::floor(flValue / flSide));
}

std::uint64_t CellKey(std::int32_t iX, std::int32_t iY)
{
    return Key(static_cast<std::uint32_t>(iX), static_cast<std::uint32_t>(iY));
}

void SetFaceNormal(std::array<SMeshVertex, 3>& corners)
{
    const SVector3 a = corners[0].position;
    const SVector3 normal = Normalize(Cross(corners[1].position - a, corners[2].position - a));
    for (SMeshVertex& corner : corners)
    {
        corner.normal = normal;
    }
}

// A point seen from above, in double precision for cutting triangles.
struct SPlanePoint
{
    double dX;
    double dY;
};

// Twice the area of the triangle a b p, positive if it turns to the left.
double Turn(const SPlanePoint& a, const SPlanePoint& b, const SPlanePoint& p)
{
    return (b.dX - a.dX) * (p.dY - a.dY) - (b.dY - a.dY) * (p.dX - a.dX);
}

SPlanePoint FromAbove(const SVector3& point)
{
    return {point.flX, point.flY};
}

// Keeps what of a convex polygon lies left of the line from a to b. The order of
// its points stays.
void CutPolygon(std::vector<SPlanePoint>& vecPolygon, const SPlanePoint& a, const SPlanePoint& b,
                std::vector<SPlanePoint>& vecBuffer)
{
    vecBuffer.clear();
    for (std::size_t i = 0; i < vecPolygon.size(); ++i)
    {
        const SPlanePoint& current = vecPolygon[i];
        const SPlanePoint& next = vecPolygon[(i + 1) % vecPolygon.size()];
        const double dCurrent = Turn(a, b, current);
        const double dNext = Turn(a, b, next);
        if (dCurrent >= 0.0)
        {
            vecBuffer.push_back(current);
        }
        if ((dCurrent > 0.0 && dNext < 0.0) || (dCurrent < 0.0 && dNext > 0.0))
        {
            const double dShare = dCurrent / (dCurrent - dNext);
            vecBuffer.push_back(
                {current.dX + (next.dX - current.dX) * dShare, current.dY + (next.dY - current.dY) * dShare});
        }
    }
    vecPolygon.swap(vecBuffer);
}

// Appends the pieces of one triangle in world coordinates, lying flLift above the
// triangles of the ground. Appends nothing if it touches none of them.
void DrapeTriangle(const std::array<SMeshVertex, 3>& corners, float flLift, const CMeshHeights& ground,
                   std::vector<SMeshVertex>& vecVertices)
{
    const SPlanePoint first = FromAbove(corners[0].position);
    const SPlanePoint second = FromAbove(corners[1].position);
    const SPlanePoint third = FromAbove(corners[2].position);
    const double dArea = Turn(first, second, third);
    if (std::abs(dArea) < SMALLEST_PIECE)
    {
        return;
    }
    const std::vector<std::size_t> vecTouching =
        ground.FindTouching(std::min({corners[0].position.flX, corners[1].position.flX, corners[2].position.flX}),
                            std::min({corners[0].position.flY, corners[1].position.flY, corners[2].position.flY}),
                            std::max({corners[0].position.flX, corners[1].position.flX, corners[2].position.flX}),
                            std::max({corners[0].position.flY, corners[1].position.flY, corners[2].position.flY}));

    std::vector<SPlanePoint> vecPolygon;
    std::vector<SPlanePoint> vecBuffer;
    std::vector<SMeshVertex> vecPiece;
    for (const std::size_t uTriangle : vecTouching)
    {
        std::array<SMeshVertex, 3> under = {ground.GetMesh().vecVertices[uTriangle],
                                            ground.GetMesh().vecVertices[uTriangle + 1],
                                            ground.GetMesh().vecVertices[uTriangle + 2]};
        double dBelow = Turn(FromAbove(under[0].position), FromAbove(under[1].position), FromAbove(under[2].position));
        if (dBelow == 0.0)
        {
            continue;
        }
        if (dBelow < 0.0)
        {
            std::swap(under[1], under[2]);
            dBelow = -dBelow;
        }
        const std::array<SVector3, 3> below = {under[0].position, under[1].position, under[2].position};
        vecPolygon = {first, second, third};
        for (std::size_t i = 0; i < below.size() && !vecPolygon.empty(); ++i)
        {
            CutPolygon(vecPolygon, FromAbove(below[i]), FromAbove(below[(i + 1) % below.size()]), vecBuffer);
        }
        if (vecPolygon.size() < 3)
        {
            continue;
        }

        vecPiece.clear();
        for (const SPlanePoint& point : vecPolygon)
        {
            // Shares of the second and third corner, of the triangle and of the
            // ground below.
            const auto flB = static_cast<float>(Turn(third, first, point) / dArea);
            const auto flC = static_cast<float>(Turn(first, second, point) / dArea);
            const float flA = 1.0F - flB - flC;
            const double dSecond = Turn(FromAbove(below[2]), FromAbove(below[0]), point) / dBelow;
            const double dThird = Turn(FromAbove(below[0]), FromAbove(below[1]), point) / dBelow;
            const double dHeight =
                below[0].flZ + dSecond * (below[1].flZ - below[0].flZ) + dThird * (below[2].flZ - below[0].flZ);
            SMeshVertex vertex = corners[0];
            vertex.position = {static_cast<float>(point.dX), static_cast<float>(point.dY),
                               static_cast<float>(dHeight) + flLift};
            // Lit like the ground at this point.
            vertex.normal =
                Normalize(under[0].normal * static_cast<float>(1.0 - dSecond - dThird) +
                          under[1].normal * static_cast<float>(dSecond) + under[2].normal * static_cast<float>(dThird));
            vertex.textureCoordinate = {
                corners[0].textureCoordinate.flX * flA + corners[1].textureCoordinate.flX * flB +
                    corners[2].textureCoordinate.flX * flC,
                corners[0].textureCoordinate.flY * flA + corners[1].textureCoordinate.flY * flB +
                    corners[2].textureCoordinate.flY * flC};
            vecPiece.push_back(vertex);
        }
        // The polygon is convex, so a fan fills it.
        for (std::size_t i = 1; i + 1 < vecPolygon.size(); ++i)
        {
            if (std::abs(Turn(vecPolygon[0], vecPolygon[i], vecPolygon[i + 1])) >= SMALLEST_PIECE)
            {
                vecVertices.insert(vecVertices.end(), {vecPiece[0], vecPiece[i], vecPiece[i + 1]});
            }
        }
    }
}

} // namespace

CTerrainHeights::CTerrainHeights(const formats::STerrain& terrain)
    : m_uGridSize(terrain.uGridSize), m_dBase(static_cast<double>(terrain.uBaseHeight) * terrain.flHeightStep),
      m_dHeightStep(terrain.flHeightStep)
{
    for (const formats::STerrainNode& node : terrain.vecNodes)
    {
        m_nodes[SizedKey(node.square.uX, node.square.uY, node.square.uSize)] = &node;
    }
}

double CTerrainHeights::Get(std::uint32_t uX, std::uint32_t uY)
{
    return Point(uX, uY, 2);
}

std::array<double, 3> CTerrainHeights::Values(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize) const
{
    std::array<double, 3> values = {0.0, 0.0, 0.0};
    const auto it = m_nodes.find(SizedKey(uX, uY, uSize));
    if (it != m_nodes.end())
    {
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            const formats::STerrainValue& value = it->second->values[i];
            const double dMagnitude = value.uMagnitude;
            values[i] = (value.bNegative ? -dMagnitude : dMagnitude) * m_dHeightStep;
        }
    }
    return values;
}

double CTerrainHeights::Lowering(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize) const
{
    // The center values of the up to four squares around the point, if it ends
    // their diagonal. The weight halves for each coordinate above 0.
    const double dCenterWeight = 0.5 / ((uX > 0 ? 2 : 1) * (uY > 0 ? 2 : 1));
    double dLowering = 0.0;
    for (std::uint32_t uSquare = 0; uSquare < 4; ++uSquare)
    {
        const bool bLeft = (uSquare & 1U) != 0;
        const bool bBelow = (uSquare & 2U) != 0;
        if ((bLeft && uX < uSize) || (bBelow && uY < uSize))
        {
            continue;
        }
        const std::uint32_t uSquareX = bLeft ? uX - uSize : uX;
        const std::uint32_t uSquareY = bBelow ? uY - uSize : uY;
        // The point is a lower left or upper right corner if bLeft equals bBelow.
        if (IsRising(uSquareX, uSquareY, uSize) == (bLeft == bBelow))
        {
            dLowering += dCenterWeight * Values(uSquareX, uSquareY, uSize)[1];
        }
    }
    // The edge values of the up to two lower and two left edges which end here.
    const double dLowerWeight = uX == 0 ? 0.25 : 0.125;
    dLowering += dLowerWeight * Values(uX, uY, uSize)[0];
    if (uX >= uSize)
    {
        dLowering += dLowerWeight * Values(uX - uSize, uY, uSize)[0];
    }
    const double dLeftWeight = uY == 0 ? 0.25 : 0.125;
    dLowering += dLeftWeight * Values(uX, uY, uSize)[2];
    if (uY >= uSize)
    {
        dLowering += dLeftWeight * Values(uX, uY - uSize, uSize)[2];
    }
    return dLowering;
}

double CTerrainHeights::Point(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize)
{
    const std::uint64_t uKey = SizedKey(uX, uY, uSize);
    const auto it = m_heights.find(uKey);
    if (it != m_heights.end())
    {
        return it->second;
    }
    double dHeight = 0.0;
    if (uX % uSize == 0 && uY % uSize == 0)
    {
        // A corner of the squares of this size: first the larger sizes, which
        // start from the one point (0, 0), then what these squares take away.
        const double dBefore = uSize >= m_uGridSize ? m_dBase : Point(uX, uY, uSize * 2);
        dHeight = dBefore - Lowering(uX, uY, uSize);
    }
    else
    {
        // A new point: the mean of the two ends of an edge or of the diagonal,
        // plus its value. An end outside the grid is moved to the last corner.
        const std::uint32_t uSquareX = uX - uX % uSize;
        const std::uint32_t uSquareY = uY - uY % uSize;
        const std::array<double, 3> values = Values(uSquareX, uSquareY, uSize);
        GridPoint a = {uSquareX, uSquareY};
        GridPoint b = a;
        double dValue = 0.0;
        if (uX % uSize != 0 && uY % uSize != 0)
        {
            const bool bRising = IsRising(uSquareX, uSquareY, uSize);
            a[1] += bRising ? 0 : uSize;
            b = {uSquareX + uSize, uSquareY + (bRising ? uSize : 0)};
            dValue = values[1];
        }
        else if (uX % uSize != 0)
        {
            b[0] += uSize;
            dValue = values[0];
        }
        else
        {
            b[1] += uSize;
            dValue = values[2];
        }
        const std::uint32_t uLast = m_uGridSize - uSize;
        const double dFirst = Point(std::min(a[0], uLast), std::min(a[1], uLast), uSize);
        const double dSecond = Point(std::min(b[0], uLast), std::min(b[1], uLast), uSize);
        dHeight = (dFirst + dSecond) / 2.0 + dValue;
    }
    m_heights.emplace(uKey, dHeight);
    return dHeight;
}

std::optional<STerrainSurface> BuildTerrainSurface(const formats::STerrain& terrain, std::string& strError,
                                                   formats::CProgress* pProgress)
{
    if (!std::has_single_bit(terrain.uGridSize) || terrain.uGridSize < 2 || !(terrain.flWidth > 0.0F))
    {
        strError = "the terrain has no usable grid";
        return std::nullopt;
    }
    STerrainSurface surface;
    formats::BeginPart(pProgress, "Building the triangles of the terrain", 0);
    BuildTriangles(terrain, surface);
    formats::BeginPart(pProgress, "Smoothing the light on the terrain", 0);
    SetSmoothNormals(surface.mesh);
    return surface;
}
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

std::vector<std::size_t> CMeshHeights::FindTouching(float flMinX, float flMinY, float flMaxX, float flMaxY) const
{
    std::vector<std::size_t> vecTriangles;
    const std::int32_t iLastX = CellOf(flMaxX, HEIGHT_CELL);
    const std::int32_t iLastY = CellOf(flMaxY, HEIGHT_CELL);
    for (std::int32_t iY = CellOf(flMinY, HEIGHT_CELL); iY <= iLastY; ++iY)
    {
        for (std::int32_t iX = CellOf(flMinX, HEIGHT_CELL); iX <= iLastX; ++iX)
        {
            const auto it = m_cells.find(CellKey(iX, iY));
            if (it == m_cells.end())
            {
                continue;
            }
            for (const std::size_t i : it->second)
            {
                const SVector3& a = m_mesh.vecVertices[i].position;
                const SVector3& b = m_mesh.vecVertices[i + 1].position;
                const SVector3& c = m_mesh.vecVertices[i + 2].position;
                if (std::max({a.flX, b.flX, c.flX}) >= flMinX && std::min({a.flX, b.flX, c.flX}) <= flMaxX &&
                    std::max({a.flY, b.flY, c.flY}) >= flMinY && std::min({a.flY, b.flY, c.flY}) <= flMaxY)
                {
                    vecTriangles.push_back(i);
                }
            }
        }
    }
    // A triangle lies in every square it touches.
    std::sort(vecTriangles.begin(), vecTriangles.end());
    vecTriangles.erase(std::unique(vecTriangles.begin(), vecTriangles.end()), vecTriangles.end());
    return vecTriangles;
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
                const std::size_t uBefore = result.vecVertices.size();
                DrapeTriangle(corners, instance.flLift, ground, result.vecVertices);
                if (result.vecVertices.size() == uBefore)
                {
                    SetFaceNormal(corners);
                    result.vecVertices.insert(result.vecVertices.end(), corners.begin(), corners.end());
                }
            }
        }
        result.vecParts.push_back({part.uMaterialSlot, uFirst, result.vecVertices.size() - uFirst});
    }
    return result;
}

} // namespace amber
