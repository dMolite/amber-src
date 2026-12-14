/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_surface.hpp
 * Purpose: Turns a terrain into heights and a surface of triangles, and lays
 *          flat meshes onto such a surface.
 * Source:  Our own analysis, see docs/formats/terrain.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/progress.hpp"
#include "formats/terrain.hpp"
#include "game/ground.hpp"
#include "math/matrix.hpp"
#include "math/vector.hpp"
#include "render/mesh_data.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace amber
{

// The heights of the points of the grid of a terrain. A height is computed when
// it is asked for, together with those it depends on, so that the large grids of
// the game cost only what is used of them. The terrain has to outlive it.
class CTerrainHeights
{
public:
    // The grid size of the terrain has to be a power of two, at least 2.
    explicit CTerrainHeights(const formats::STerrain& terrain);

    // The height in world units of the point (uX, uY), both below the grid size.
    double Get(std::uint32_t uX, std::uint32_t uY);

private:
    // The height of a point of the grid with the spacing uSize / 2, after all
    // squares of uSize and larger ones have taken effect.
    double Point(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize);
    // What the squares of uSize take away from their corner (uX, uY).
    double Lowering(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize) const;
    // The three values of a square in world units, all 0 without a node.
    std::array<double, 3> Values(std::uint32_t uX, std::uint32_t uY, std::uint32_t uSize) const;

    std::uint32_t m_uGridSize;
    double m_dBase;
    double m_dHeightStep;
    // The nodes by their square.
    std::unordered_map<std::uint64_t, const formats::STerrainNode*> m_nodes;
    std::unordered_map<std::uint64_t, double> m_heights;
};

struct STerrainSurface
{
    // One part with the material slot 0, in world coordinates. Vertices at the
    // same place share a normal, which makes the light change smoothly.
    SMesh mesh;
    // The edges of the cells on the surface, two points per line.
    std::vector<SVector3> vecLines;
};

// The surface of the leaves of the tree as described in docs/formats/terrain.md.
// That description is checked against the original game for leaves up to 8 steps;
// how the game draws larger ones is not known. Returns nothing and a reason in
// strError for a terrain without a usable grid.
// pProgress, if given, gets a part for each stage of the work.
std::optional<STerrainSurface> BuildTerrainSurface(const formats::STerrain& terrain, std::string& strError,
                                                   formats::CProgress* pProgress = nullptr);

// Heights of a mesh of triangles seen from above. The mesh has to outlive it.
class CMeshHeights : public IGround
{
public:
    explicit CMeshHeights(const SMesh& mesh);

    // Nothing outside all triangles.
    std::optional<float> Find(float flX, float flY) const override;

    // First vertices of all triangles which may reach into the rectangle seen from
    // above, each once and in the order of the mesh.
    std::vector<std::size_t> FindTouching(float flMinX, float flMinY, float flMaxX, float flMaxY) const;

    const SMesh& GetMesh() const
    {
        return m_mesh;
    }

private:
    const SMesh& m_mesh;
    // First vertices of the triangles which touch a square of the plane.
    std::unordered_map<std::uint64_t, std::vector<std::size_t>> m_cells;
};

// A flat mesh and where it lies.
struct SDrapedInstance
{
    SMatrix4 transform;
    // Height above the ground, which orders overlapping instances.
    float flLift;
};

// Lays copies of a flat mesh onto the ground: the result is in world
// coordinates and has the parts of the mesh. Every triangle is cut along the
// triangles of the ground, so that it lies exactly the lift above them
// everywhere. The pieces take the normals of the ground, so that they are lit
// like it. What reaches beyond the ground is left out; a triangle wholly outside
// it stays where it is, with the normal of its face.
SMesh DrapeMesh(const SMesh& mesh, std::span<const SDrapedInstance> instances, const CMeshHeights& ground);

} // namespace amber
