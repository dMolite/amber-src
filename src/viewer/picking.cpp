/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    picking.cpp
 * Purpose: Intersection of rays with spheres and triangles.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "viewer/picking.hpp"

#include <cmath>

namespace amber
{

bool PassesSphere(const SRay& ray, const SVector3& center, float flRadius)
{
    const SVector3 to = center - ray.origin;
    const float flAlong = Dot(to, ray.direction);
    const float flSquaredDistance = Dot(to, to);
    if (flSquaredDistance <= flRadius * flRadius)
    {
        return true;
    }
    return flAlong > 0.0F && flSquaredDistance - flAlong * flAlong <= flRadius * flRadius;
}

std::optional<float> HitMesh(const SMesh& mesh, const SMatrix4& transform, const SRay& ray)
{
    std::optional<float> nearest;
    for (std::size_t i = 0; i + 2 < mesh.vecVertices.size(); i += 3)
    {
        // Solves origin + t * direction = a + u * first + v * second.
        const SVector3 a = TransformPoint(transform, mesh.vecVertices[i].position);
        const SVector3 first = TransformPoint(transform, mesh.vecVertices[i + 1].position) - a;
        const SVector3 second = TransformPoint(transform, mesh.vecVertices[i + 2].position) - a;
        const SVector3 across = Cross(ray.direction, second);
        const float flDeterminant = Dot(first, across);
        if (std::abs(flDeterminant) < 1e-8F)
        {
            continue;
        }
        const SVector3 offset = ray.origin - a;
        const float flU = Dot(offset, across) / flDeterminant;
        if (flU < 0.0F || flU > 1.0F)
        {
            continue;
        }
        const SVector3 turned = Cross(offset, first);
        const float flV = Dot(ray.direction, turned) / flDeterminant;
        if (flV < 0.0F || flU + flV > 1.0F)
        {
            continue;
        }
        const float flDistance = Dot(second, turned) / flDeterminant;
        if (flDistance > 0.0F && (!nearest || flDistance < *nearest))
        {
            nearest = flDistance;
        }
    }
    return nearest;
}

} // namespace amber
