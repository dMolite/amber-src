/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    picking.hpp
 * Purpose: Finds out what a ray hits, to name the object the camera looks at.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/matrix.hpp"
#include "math/vector.hpp"
#include "render/mesh_data.hpp"

#include <optional>

namespace amber
{

struct SRay
{
    SVector3 origin;
    // Of length 1.
    SVector3 direction;
};

// True if the ray passes through the sphere or starts in it.
bool PassesSphere(const SRay& ray, const SVector3& center, float flRadius);

// Distance to the nearest triangle of the transformed mesh in front of the
// origin, both sides counting. Nothing if the ray misses.
std::optional<float> HitMesh(const SMesh& mesh, const SMatrix4& transform, const SRay& ray);

} // namespace amber
