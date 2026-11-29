/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    terrain_surface.hpp
 * Purpose: Builds an approximate surface of a terrain: the fine levels from the
 *          values of the file, the coarse ones fitted to heights of placed
 *          objects, mostly plants.
 * Source:  Our own analysis, see docs/formats/terrain.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/terrain.hpp"
#include "math/matrix.hpp"
#include "math/vector.hpp"
#include "render/mesh_data.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace amber
{

struct STerrainSurface
{
    // One part with the material slot 0, in world coordinates.
    SMesh mesh;
    // The edges of the cells on the surface, two points per line.
    std::vector<SVector3> vecLines;
    // Number of height marks the coarse levels were fitted to.
    std::size_t uMarks = 0;
    // The middle distance in height between those marks and the surface.
    float flError = 0.0F;
    // The same surface with a smooth difference added which brings it towards the
    // marks. This is not derived from the terrain file and hides the errors of
    // the surface.
    SMesh correctedMesh;
    std::vector<SVector3> vecCorrectedLines;
    float flCorrectedError = 0.0F;
};

// Heights of a mesh of triangles seen from above. The mesh has to outlive it.
class CMeshHeights
{
public:
    explicit CMeshHeights(const SMesh& mesh);

    // Nothing outside all triangles.
    std::optional<float> Find(float flX, float flY) const;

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
// coordinates, cut into small triangles whose corners follow the heights, with
// the parts of the mesh. Corners outside the ground keep their height.
SMesh DrapeMesh(const SMesh& mesh, std::span<const SDrapedInstance> instances, const CMeshHeights& ground);

// True if a model with this name is a plant, whose lowest point usually lies on
// the ground.
bool IsGroundPlant(std::string_view strModelName);

// Some other objects tell about the ground as well, mostly where no plants grow:
// rocks and foundation walls. Appends the marks of such a placed mesh: the middle
// of its lowest points for a rock, each of its lowest points for a wall. Nothing
// is appended for other models. These marks need not agree with their neighbours.
void AppendObjectMarks(std::string_view strModelName, const SMesh& mesh, const SMatrix4& transform,
                       std::vector<SVector3>& vecMarks);

// The position of a placed mesh with the height of its lowest point: what a
// plant tells about the ground. The position itself often lies well above it.
SVector3 FindFootPoint(const SMesh& mesh, const SVector3& position, const SMatrix4& transform);

// Keeps the positions which agree in height with others close to them.
std::vector<SVector3> SelectGroundMarks(const std::vector<SVector3>& vecPositions);

// This is an approximation, not the surface of the original game: how the
// coarsest levels follow from the file is not known, so they are fitted to the
// marks, and the rule for the finer ones is our best interpretation. Far from
// all marks the shape means little. Returns nothing and a reason in strError if
// there are too few marks inside the area.
std::optional<STerrainSurface> BuildTerrainSurface(const formats::STerrain& terrain, std::span<const SVector3> marks,
                                                   std::string& strError);

} // namespace amber
