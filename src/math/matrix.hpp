/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    matrix.hpp
 * Purpose: 4x4 matrices for the camera, laid out as OpenGL expects them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"

#include <array>

namespace amber
{

// Column-major: the element in row r and column c is flValues[c * 4 + r].
struct SMatrix4
{
    std::array<float, 16> flValues{};
};

constexpr SMatrix4 IDENTITY = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};

// Applies b first, then a.
SMatrix4 Multiply(const SMatrix4& a, const SMatrix4& b);

// Right-handed perspective projection with depth from -1 to 1.
// flVerticalFov is in radians.
SMatrix4 Perspective(float flVerticalFov, float flAspect, float flNear, float flFar);

// View matrix of a camera at eye looking at target. up must not be parallel to
// the viewing direction.
SMatrix4 LookAt(const SVector3& eye, const SVector3& target, const SVector3& up);

// Transforms a point and performs the perspective division.
SVector3 TransformPoint(const SMatrix4& matrix, const SVector3& point);

// Turns and scales a direction, without the shift. Like the scene shader it
// does not normalize, which is right for matrices that scale evenly.
SVector3 TransformDirection(const SMatrix4& matrix, const SVector3& direction);

} // namespace amber
